#ifndef TASK_H_
#define TASK_H_

#include <croncpp.h>
#include <map>
#include <pico/mutex.h>
#include <string>

typedef struct __task {
	std::string name;
	std::string cron_expr;
	cron::cronexpr cron;
} task_t;

class TaskManager {
private:
	std::map<std::string, task_t> tasks;
	TaskManager();
	~TaskManager() = default;

public:
	TaskManager(const TaskManager &) = delete;
	TaskManager &operator=(const TaskManager &) = delete;
	static TaskManager *get_instance();
};

#endif /* TASK_H_ */
