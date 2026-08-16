#include "task.h"

#include "util.h"
#include <croncpp.h>
#include <hardware/sync.h>
#include <pico/time.h>

TaskManager *TaskManager::get_instance() {
  static TaskManager *__instance = nullptr;
  const uint32_t save = save_and_disable_interrupts();
  if (__instance == nullptr) {
    __instance = new TaskManager();
  }
  restore_interrupts(save);
  return __instance;
}

TaskManager::TaskManager() {
  tasks = std::map<std::string, task_t>();
  critical_section_init(&cs);
}

void TaskManager::tick(time_t now) {
  std::vector<std::function<void()>> due;

  critical_section_enter_blocking(&cs);
  due.reserve(tasks.size());
  for (auto &task : tasks) {
    const auto next_exec_time =
        cron::cron_next(task.second.cron_expr, last_tick);
    if (next_exec_time <= now) {
      due.push_back(task.second.callback);
    }
  }
  last_tick = now;
  critical_section_exit(&cs);

  for (const auto &callback : due) {
    callback();
  }
}

const task_t *TaskManager::register_task(const std::string &name,
                                         const std::string &cron_str,
                                         std::function<void()> callback,
                                         const std::string &signal_name) {
  cron::cronexpr expr;
  try {
    expr = cron::make_cron(cron_str);
  } catch (const std::exception &e) {
    safe_printf("Failed to register task %s with cron expression %s: %s\n",
                name.c_str(), cron_str.c_str(), e.what());
    return nullptr;
  }

  critical_section_enter_blocking(&cs);
  if (tasks.find(name) != tasks.end()) {
    critical_section_exit(&cs);
    safe_printf("Task with name %s already exists, skipping registration\n",
                name.c_str());
    return nullptr;
  }
  tasks[name] = {
      .name = name,
      .cron_str = cron_str,
      .cron_expr = expr,
      .signal_name = signal_name,
      .callback = callback,
  };
  const task_t *registered = &tasks[name];
  critical_section_exit(&cs);

  return registered;
}

bool TaskManager::delete_task(const std::string &name) {
  critical_section_enter_blocking(&cs);
  const auto erased = tasks.erase(name);
  critical_section_exit(&cs);
  return erased != 0;
}

std::vector<task_info_t> TaskManager::list_tasks() {
  std::vector<task_info_t> infos;
  critical_section_enter_blocking(&cs);
  infos.reserve(tasks.size());
  for (const auto &[name, task] : tasks) {
    infos.push_back({
        .name = task.name,
        .cron_str = task.cron_str,
        .signal_name = task.signal_name,
    });
  }
  critical_section_exit(&cs);
  return infos;
}

void TaskManager::start_auto_tick() {
  static repeating_timer_t timer;
  if (!add_repeating_timer_ms(
          -1000,
          [](repeating_timer_t *t) -> bool {
            auto instance = TaskManager::get_instance();
            instance->tick(time(nullptr));
            return true;
          },
          nullptr, &timer)) {
    safe_printf("Failed to start the task auto tick timer\n");
  }
}
