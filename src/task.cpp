#include "task.h"

#include "util.h"
#include <croncpp.h>
#include <pico/mutex.h>
#include <pico/time.h>

auto_init_mutex(mtx);
TaskManager *TaskManager::get_instance() {
  static TaskManager *__instance = nullptr;
  mutex_enter_blocking(&mtx);
  if (__instance == nullptr) {
    __instance = new TaskManager();
  }
  mutex_exit(&mtx);
  return __instance;
}

TaskManager::TaskManager() { tasks = std::map<std::string, task_t>(); }

void TaskManager::tick(time_t now) {
  mutex_enter_blocking(&mtx);
  for (auto &task : tasks) {
    const auto next_exec_time =
        cron::cron_next(task.second.cron_expr, last_tick);
    if (next_exec_time <= now) {
      task.second.callback();
    }
  }
  last_tick = now;
  mutex_exit(&mtx);
}

const task_t *TaskManager::register_task(const std::string &name,
                                         const std::string &cron_str,
                                         std::function<void()> callback) {
  mutex_enter_blocking(&mtx);
  if (tasks.find(name) != tasks.end()) {
    mutex_exit(&mtx);
    safe_printf("Task with name %s already exists, skipping registration\n",
                name.c_str());
    return nullptr;
  }
  cron::cronexpr expr;
  try {
    expr = cron::make_cron(cron_str);
  } catch (const std::exception &e) {
    mutex_exit(&mtx);
    safe_printf("Failed to register task %s with cron expression %s: %s\n",
                name.c_str(), cron_str.c_str(), e.what());
    return nullptr;
  }
  tasks[name] = {
      .name = name,
      .cron_expr = expr,
      .callback = callback,
  };

  mutex_exit(&mtx);
  return &tasks[name];
}

void TaskManager::start_auto_tick() {
  add_repeating_timer_ms(
      -1000,
      [](auto *t) -> bool {
        safe_printf("tick\n");
        auto instance = TaskManager::get_instance();
        instance->tick(time(nullptr));
        return true;
      },
      nullptr, nullptr);
}
