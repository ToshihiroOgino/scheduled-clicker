#include "task.h"

#include <croncpp.h>
#include <pico/mutex.h>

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
