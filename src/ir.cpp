#include "ir.h"

#include "storage.h"
#include <cstdio>
#include <hardware/clocks.h>
#include <hardware/gpio.h>
#include <hardware/pwm.h>
#include <hardware/sync.h>
#include <hardware/timer.h>

#define __GPIO_IRQ_EVENT_MASK (GPIO_IRQ_EDGE_FALL | GPIO_IRQ_EDGE_RISE)

IR *IR::get_instance() {
  static IR *__instance = nullptr;
  // Reachable from IRQ contexts (lwIP callbacks behind the HTTP API, and the
  // task tick alarm), so this must not block.
  const uint32_t save = save_and_disable_interrupts();
  if (__instance == nullptr) {
    __instance = new IR();
  }
  restore_interrupts(save);
  return __instance;
}

void sensor_irq_handler(uint gpio, uint32_t events);

static __signal_record_buffer_t __record_buffer;

IR::IR()
    : sensor_pin(__IR_SENSOR_PIN), pwm_pin(__IR_PWM_PIN),
      pwm_slice(pwm_gpio_to_slice_num(pwm_pin)),
      pwm_wrap(clock_get_hz(clk_sys) / 38000 - 1) {
  __record_buffer.pin = sensor_pin;
  __record_buffer.data_len = 0;
  sem_init(&__record_buffer.done, 0, 1);
  critical_section_init(&data_cs);
  critical_section_init(&req_cs);
  gpio_init(sensor_pin);
  gpio_set_dir(sensor_pin, GPIO_IN);
  gpio_set_irq_enabled_with_callback(sensor_pin, __GPIO_IRQ_EVENT_MASK, false,
                                     sensor_irq_handler);
}

IR::~IR() {
  critical_section_deinit(&data_cs);
  critical_section_deinit(&req_cs);
  gpio_deinit(pwm_pin);
}

void _init_pwm(uint pwm_pin, uint pwm_slice, uint16_t pwm_wrap) {
  gpio_set_function(pwm_pin, GPIO_FUNC_PWM);
  pwm_config config = pwm_get_default_config();
  pwm_config_set_wrap(&config, pwm_wrap);
  pwm_init(pwm_slice, &config, true);
  pwm_set_gpio_level(pwm_pin, 0);
}

static bool record_watcher_callback(__unused repeating_timer_t *rt) {
  const auto now = time_us_64();
  const bool timeout = now >= __record_buffer.begin_at + __RECORD_TIMEOUT_US;
  const bool reached_max_duration =
      (__record_buffer.data_len > 0 &&
       now >= __record_buffer.data[0] + __MAX_RECORD_TOTAL_DURATION_US);
  if (timeout || reached_max_duration) {
    sem_release(&__record_buffer.done);
    // false cancels this repeating timer.
    return false;
  }
  return true;
}

IrResult IR::record_signal(const std::string &name) {
  if (signal_data_map.size() >= __MAX_RECORD_ENTRYS) {
    return IrResult::ERR_ENTRY_ALREADY_FULL;
  } else if (signal_data_map.find(name) != signal_data_map.end()) {
    return IrResult::ERR_DUPE_NAME;
  }

  // Drop any permit left over from a previous run before arming the watcher.
  sem_reset(&__record_buffer.done, 0);
  __record_buffer.data_len = 0;
  __record_buffer.edge_count = 0;
  __record_buffer.begin_at = time_us_64();
  gpio_set_irq_enabled(sensor_pin, __GPIO_IRQ_EVENT_MASK, true);

  repeating_timer_t timer;
  if (!add_repeating_timer_ms(-__RECORD_TIMEOUT_CHECK_INTERVAL_MS,
                              record_watcher_callback, nullptr, &timer)) {
    gpio_set_irq_enabled(sensor_pin, __GPIO_IRQ_EVENT_MASK, false);
    return IrResult::ERR_TIMEOUT;
  }

  // Wait for the watcher to close the capture window. The extra margin over
  // __RECORD_TIMEOUT_US is a safety net: without it, a watcher that never runs
  // would block the main loop forever and take the watchdog down with it.
  const bool signalled = sem_acquire_timeout_us(
      &__record_buffer.done,
      __RECORD_TIMEOUT_US + 2 * __RECORD_TIMEOUT_CHECK_INTERVAL_MS * 1000);

  gpio_set_irq_enabled(sensor_pin, __GPIO_IRQ_EVENT_MASK, false);
  if (!signalled) {
    cancel_repeating_timer(&timer);
    return IrResult::ERR_TIMEOUT;
  }

  auto res = IrResult::OK;
  if (__record_buffer.edge_count > __record_buffer.data_len) {
    res = IrResult::ERR_TOO_MANY_EDGES;
  } else if (__record_buffer.data_len == 0) {
    res = IrResult::ERR_TIMEOUT;
  } else {
    const auto signal_begin = __record_buffer.data[0];
    std::vector<uint32_t> signal;
    for (size_t i = 0; i < __record_buffer.data_len; i++) {
      signal.push_back(
          static_cast<uint32_t>(__record_buffer.data[i] - signal_begin));
    }
    critical_section_enter_blocking(&data_cs);
    signal_data_map[name] = signal;
    critical_section_exit(&data_cs);
    // Runs from the main loop, so the flash write cannot collide with the edge
    // capture above. On failure the signal stays usable until the next reboot,
    // but the caller is told it was not persisted.
    if (!storage::save_signal(name, signal)) {
      res = IrResult::ERR_STORAGE;
    }
  }

  return res;
}

bool IR::restore_signal(const std::string &name, std::vector<uint32_t> edges) {
  if (signal_data_map.size() >= __MAX_RECORD_ENTRYS) {
    return false;
  }
  critical_section_enter_blocking(&data_cs);
  const bool inserted = signal_data_map.emplace(name, std::move(edges)).second;
  critical_section_exit(&data_cs);
  return inserted;
}

IrResult IR::play_signal(const std::string &name) {
  const auto it = signal_data_map.find(name);
  if (it == signal_data_map.end()) {
    return IrResult::ERR_NOT_FOUND;
  }

  _init_pwm(pwm_pin, pwm_slice, pwm_wrap);

  bool is_high = true;
  size_t idx = 0;
  const auto begin_at = time_us_64();
  const auto duty_cycle_on = pwm_wrap / 4;
  const auto duty_cycle_off = 0;
  const auto num_edges = it->second.size();
  int num_edge = 0;
  while (idx < num_edges) {
    const auto elapsed = time_us_64() - begin_at;
    if (elapsed >= it->second[idx]) {
      if (is_high) {
        pwm_set_gpio_level(pwm_pin, duty_cycle_on);
      } else {
        pwm_set_gpio_level(pwm_pin, duty_cycle_off);
      }
      num_edge++;
      is_high = !is_high;
      idx++;
    }
  }

  gpio_deinit(pwm_pin);

  return IrResult::OK;
}

IrResult IR::delete_signal(const std::string &name) {
  critical_section_enter_blocking(&data_cs);
  const bool exists = signal_data_map.find(name) != signal_data_map.end();
  critical_section_exit(&data_cs);
  if (!exists) {
    return IrResult::ERR_NOT_FOUND;
  }

  // Flash first: dropping the entry from RAM while the record survives would
  // make the signal reappear on the next boot. Keeping it lets the user retry.
  if (!storage::erase_signal(name)) {
    return IrResult::ERR_STORAGE;
  }

  critical_section_enter_blocking(&data_cs);
  signal_data_map.erase(name);
  critical_section_exit(&data_cs);
  return IrResult::OK;
}

std::vector<std::string> IR::list_signals() const {
  std::vector<std::string> names;
  critical_section_enter_blocking(&data_cs);
  names.reserve(signal_data_map.size());
  for (const auto &[name, data] : signal_data_map) {
    names.push_back(name);
  }
  critical_section_exit(&data_cs);
  return names;
}

bool IR::request(IrRequestType type, const std::string &name) {
  if (type == IrRequestType::NONE) {
    return false;
  }
  // Copy (and therefore allocate) outside of the critical section, then hand
  // the buffer over by swapping pointers.
  std::string incoming(name);

  critical_section_enter_blocking(&req_cs);
  const bool accepted = pending_type == IrRequestType::NONE;
  if (accepted) {
    pending_name.swap(incoming);
    pending_type = type;
  }
  critical_section_exit(&req_cs);

  return accepted;
}

void IR::process_pending() {
  IrRequestType type;
  std::string name;

  critical_section_enter_blocking(&req_cs);
  type = pending_type;
  name.swap(pending_name);
  pending_type = IrRequestType::NONE;
  critical_section_exit(&req_cs);

  IrResult res;
  switch (type) {
  case IrRequestType::RECORD:
    res = record_signal(name);
    break;
  case IrRequestType::PLAY:
    res = play_signal(name);
    break;
  case IrRequestType::DELETE:
    res = delete_signal(name);
    break;
  default:
    return;
  }

  critical_section_enter_blocking(&req_cs);
  last_type = type;
  last_result = res;
  critical_section_exit(&req_cs);

  printf("IR %s '%s': %s\n", to_string(type).c_str(), name.c_str(),
         to_string(res).c_str());
}

IrRequestType IR::get_last_request() const {
  critical_section_enter_blocking(&req_cs);
  const auto type = last_type;
  critical_section_exit(&req_cs);
  return type;
}

IrResult IR::get_last_result() const {
  critical_section_enter_blocking(&req_cs);
  const auto res = last_result;
  critical_section_exit(&req_cs);
  return res;
}

void sensor_irq_handler(uint gpio, uint32_t events) {
  if (gpio != __record_buffer.pin)
    return;
  if (__record_buffer.data_len < __MAX_SIGNAL_DATA_LEN) {
    __record_buffer.data[__record_buffer.data_len++] = time_us_64();
  }
  __record_buffer.edge_count++;
}

std::string to_string(IrResult res) {
  switch (res) {
  case IrResult::OK:
    return "OK";
  case IrResult::ERR_DUPE_NAME:
    return "Duplicate name";
  case IrResult::ERR_TIMEOUT:
    return "Timeout";
  case IrResult::ERR_NOT_FOUND:
    return "Not found";
  case IrResult::ERR_TOO_MANY_EDGES:
    return "Too many edges";
  case IrResult::ERR_ENTRY_ALREADY_FULL:
    return "Entry already full";
  case IrResult::ERR_STORAGE:
    return "Storage failure";
  default:
    return "Unknown error";
  }
}

std::string to_string(IrRequestType type) {
  switch (type) {
  case IrRequestType::NONE:
    return "none";
  case IrRequestType::RECORD:
    return "record";
  case IrRequestType::PLAY:
    return "play";
  case IrRequestType::DELETE:
    return "delete";
  default:
    return "unknown";
  }
}
