#include "app.h"

#include "alarm.h"
#include "ir.h"
#include "storage.h"
#include "task.h"
#include <cassert>
#include <hardware/watchdog.h>
#include <optional>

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

void app_poll() {
  IR::get_instance()->process_pending();
  storage::poll();
}

namespace {

app_result_t ok(const std::string &message) {
  return {AppStatus::OK, message};
}

app_result_t error(AppStatus status, const std::string &message) {
  return {status, message};
}

/// \return nullopt when the value fits in a stored record
std::optional<app_result_t> reject_bad_field(const std::string &value,
                                             size_t max_len,
                                             const char *what) {
  if (value.empty()) {
    return error(AppStatus::ERR_INVALID_ARG,
                 std::string(what) + " must not be empty");
  }
  if (value.size() > max_len) {
    return error(AppStatus::ERR_INVALID_ARG,
                 std::string(what) + " must be at most " +
                     std::to_string(max_len) + " characters");
  }
  return std::nullopt;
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
  const auto rejected =
      reject_bad_field(signal_name, STORAGE_MAX_NAME_LEN, "signal name");
  if (rejected.has_value()) {
    return *rejected;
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

ir_status_t last_ir_status() {
  const auto *ir = IR::get_instance();
  const auto result = ir->get_last_result();
  return {
      .request = to_string(ir->get_last_request()),
      .result = to_string(result),
      .ok = result == IrResult::OK,
  };
}

app_result_t create_task(const std::string &task_name,
                         const std::string &cron_expr,
                         const std::string &signal_name) {
  for (const auto &rejected :
       {reject_bad_field(task_name, STORAGE_MAX_NAME_LEN, "task name"),
        reject_bad_field(cron_expr, STORAGE_MAX_CRON_LEN, "cron expression"),
        reject_bad_field(signal_name, STORAGE_MAX_NAME_LEN, "signal name")}) {
    if (rejected.has_value()) {
      return *rejected;
    }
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
                 "task name is already used, the cron expression is invalid, "
                 "or the task store is full");
  }
  storage::mark_tasks_dirty();
  return ok("task created");
}

app_result_t delete_task(const std::string &task_name) {
  const auto rejected =
      reject_bad_field(task_name, STORAGE_MAX_NAME_LEN, "task name");
  if (rejected.has_value()) {
    return *rejected;
  }
  if (!TaskManager::get_instance()->delete_task(task_name)) {
    return error(AppStatus::ERR_NOT_FOUND, "no such task");
  }
  storage::mark_tasks_dirty();
  return ok("task deleted");
}

std::vector<task_info_t> list_tasks() {
  return TaskManager::get_instance()->list_tasks();
}

} // namespace usecase
