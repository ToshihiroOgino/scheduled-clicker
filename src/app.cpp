#include "app.h"

#include "alarm.h"
#include "ir.h"
#include "task.h"
#include <cassert>
#include <hardware/watchdog.h>

#define WATCHDOG_INTERVAL_MS 10000
#define WATCHDOG_UPDATE_INTERVAL_MS 5000

void feed_watchdog_periodically() {
  watchdog_update();
  set_alarm_after(WATCHDOG_UPDATE_INTERVAL_MS,
                  []() { feed_watchdog_periodically(); });
}

void init_watchdog() {
  static_assert(WATCHDOG_UPDATE_INTERVAL_MS < WATCHDOG_INTERVAL_MS);
  watchdog_enable(WATCHDOG_INTERVAL_MS, 1);
  feed_watchdog_periodically();
}

void app_poll() { IR::get_instance()->process_pending(); }

namespace {

app_result_t ok(const std::string &message) {
  return {AppStatus::OK, message};
}

app_result_t error(AppStatus status, const std::string &message) {
  return {status, message};
}

/**
 * \brief Queue an IR operation and translate the outcome into an app_result_t.
 *
 * The signal name is not validated against the store here: reading it would
 * require the IR mutex, which process_pending() may hold for the whole duration
 * of a recording. The real result is reported by IR::process_pending().
 */
app_result_t queue_ir(IrRequestType type, const std::string &signal_name,
                      const std::string &accepted_message) {
  if (signal_name.empty()) {
    return error(AppStatus::ERR_INVALID_ARG, "signal name must not be empty");
  }
  if (!IR::get_instance()->request(type, signal_name)) {
    return error(AppStatus::ERR_BUSY,
                 "another IR operation is still in progress");
  }
  return {AppStatus::ACCEPTED, accepted_message};
}

} // namespace

namespace usecase {

app_result_t send_ir(const std::string &signal_name) {
  return queue_ir(IrRequestType::PLAY, signal_name, "signal send queued");
}

app_result_t record_ir(const std::string &signal_name) {
  return queue_ir(IrRequestType::RECORD, signal_name, "signal record queued");
}

app_result_t delete_ir(const std::string &signal_name) {
  return queue_ir(IrRequestType::DELETE, signal_name, "signal delete queued");
}

std::vector<std::string> list_irs() { return IR::get_instance()->list_signals(); }

app_result_t create_task(const std::string &task_name,
                         const std::string &cron_expr,
                         const std::string &signal_name) {
  if (task_name.empty()) {
    return error(AppStatus::ERR_INVALID_ARG, "task name must not be empty");
  }
  if (cron_expr.empty()) {
    return error(AppStatus::ERR_INVALID_ARG,
                 "cron expression must not be empty");
  }
  if (signal_name.empty()) {
    return error(AppStatus::ERR_INVALID_ARG, "signal name must not be empty");
  }

  // The signal is looked up when the task fires, not now; a task may be created
  // before its signal has been recorded.
  const auto callback = [signal_name]() {
    IR::get_instance()->request(IrRequestType::PLAY, signal_name);
  };
  const auto *task = TaskManager::get_instance()->register_task(
      task_name, cron_expr, callback, signal_name);
  if (task == nullptr) {
    return error(AppStatus::ERR_DUPLICATED,
                 "task name is already used, or the cron expression is invalid");
  }
  return ok("task created");
}

app_result_t delete_task(const std::string &task_name) {
  if (task_name.empty()) {
    return error(AppStatus::ERR_INVALID_ARG, "task name must not be empty");
  }
  if (!TaskManager::get_instance()->delete_task(task_name)) {
    return error(AppStatus::ERR_NOT_FOUND, "no such task");
  }
  return ok("task deleted");
}

std::vector<task_info_t> list_tasks() {
  return TaskManager::get_instance()->list_tasks();
}

} // namespace usecase
