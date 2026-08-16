#ifndef TASK_H_
#define TASK_H_

#include <croncpp.h>
#include <functional>
#include <map>
#include <pico/critical_section.h>
#include <string>
#include <vector>

/// Upper bound on registered tasks, chosen so the whole set fits in one flash
/// page (see storage.cpp).
#define __MAX_TASKS 16

/// Ticks are one second apart, so a gap wider than this means the clock was
/// stepped (the first SNTP sync moves it by decades) rather than that
/// executions were missed. Such a tick only re-establishes the baseline.
#define __MAX_TICK_GAP_SEC 300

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
  /// Until the first tick there is no window to evaluate the cron expressions
  /// against, so that tick only records the time.
  bool has_ticked = false;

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
