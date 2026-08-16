#ifndef TASK_H_
#define TASK_H_

#include <croncpp.h>
#include <functional>
#include <map>
#include <pico/critical_section.h>
#include <string>
#include <vector>

typedef struct __task {
  std::string name;
  std::string cron_str;
  cron::cronexpr cron_expr;
  std::string signal_name;
  std::function<void()> callback;
} task_t;

/// Listing view of a task. Unlike task_t it carries no callback, so it can be
/// copied out of the manager and handed to the API layer.
typedef struct __task_info {
  std::string name;
  std::string cron_str;
  std::string signal_name;
} task_info_t;

class TaskManager {
private:
  std::map<std::string, task_t> tasks;
  critical_section_t cs;
  TaskManager();
  ~TaskManager() = default;
  time_t last_tick = 0;

public:
  TaskManager(const TaskManager &) = delete;
  TaskManager &operator=(const TaskManager &) = delete;
  static TaskManager *get_instance();
  const task_t *register_task(const std::string &name,
                              const std::string &cron_expr,
                              std::function<void()> callback,
                              const std::string &signal_name = "");
  /// \return false if no task with that name is registered
  bool delete_task(const std::string &name);
  std::vector<task_info_t> list_tasks();
  void tick(time_t now);
  void start_auto_tick();
};

#endif /* TASK_H_ */
