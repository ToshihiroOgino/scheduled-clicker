#ifndef APP_H_
#define APP_H_

#include "task.h"
#include <string>
#include <vector>

void init_watchdog();

/**
 * \brief Run the deferred work queued by the use cases. Must be called from the
 * main loop, never from an IRQ context.
 */
void app_poll();

enum class AppStatus {
  OK,
  /// The request was queued and will run from the main loop.
  ACCEPTED,
  ERR_INVALID_ARG,
  ERR_NOT_FOUND,
  ERR_DUPLICATED,
  ERR_BUSY,
};

typedef struct __app_result {
  AppStatus status;
  std::string message;
} app_result_t;

/// Outcome of the last IR operation the main loop ran. The IR endpoints only
/// queue their request, so this is how the caller learns what came of it.
typedef struct __ir_status {
  std::string request;
  std::string result;
  bool ok;
} ir_status_t;

namespace usecase {
app_result_t send_ir(const std::string &signal_name);
app_result_t record_ir(const std::string &signal_name);
app_result_t delete_ir(const std::string &signal_name);
std::vector<std::string> list_irs();
ir_status_t last_ir_status();
app_result_t create_task(const std::string &task_name,
                         const std::string &cron_expr,
                         const std::string &signal_name);
app_result_t delete_task(const std::string &task_name);
std::vector<task_info_t> list_tasks();
} // namespace usecase

#endif /* APP_H_ */
