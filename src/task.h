#ifndef TASK_H_
#define TASK_H_

#include <croncpp.h>
#include <functional>
#include <map>
#include <pico/mutex.h>
#include <string>

typedef struct __task {
	std::string name;
	cron::cronexpr cron_expr;
	std::function<void()> callback;
} task_t;

class TaskManager {
private:
	std::map<std::string, task_t> tasks;
	TaskManager();
	~TaskManager() = default;
	time_t last_tick = 0;

public:
	TaskManager(const TaskManager &) = delete;
	TaskManager &operator=(const TaskManager &) = delete;
	static TaskManager *get_instance();
	void set_last_tick(time_t now) { last_tick = now; }
	void tick(time_t now);
	const task_t *register_task(const std::string &name,
	                            const std::string &cron_expr,
	                            std::function<void()> callback);
};

#endif /* TASK_H_ */
