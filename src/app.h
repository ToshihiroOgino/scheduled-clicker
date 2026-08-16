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

/**
 * The use cases below are the only entry point the HTTP layer is allowed to
 * use. They are safe to call from an lwIP callback: none of them blocks.
 */
namespace usecase {
app_result_t send_ir(const std::string &signal_name);
app_result_t record_ir(const std::string &signal_name);
app_result_t delete_ir(const std::string &signal_name);
app_result_t create_task(const std::string &task_name,
                         const std::string &cron_expr,
                         const std::string &signal_name);
app_result_t delete_task(const std::string &task_name);
std::vector<task_info_t> list_tasks();
} // namespace usecase

#endif /* APP_H_ */
