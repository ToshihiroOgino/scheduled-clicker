#include "task.h"
#include <unity.h>

static int counter = 0;

void test_task_manager() {
	auto *task_manager = TaskManager::get_instance();
	TEST_ASSERT_NOT_NULL(task_manager);

	printf("Testing task manager with cron expression: %s\n", "59 * * * *");

	const std::string task1_name = "task_1";
	const auto task1_callback = []() { counter++; };
	const auto task1 =
	    task_manager->register_task(task1_name, "59 * * * *", task1_callback);
	TEST_ASSERT_EQUAL_STRING(task1_name.c_str(), task1->name.c_str());
	TEST_ASSERT_EQUAL_PTR(&task1_callback, &(task1->callback));

	printf("Testing task manager with cron expression: %s\n", "59 * * * *");

	cron::cron_next(task1->cron_expr, 0);
	TEST_ASSERT_EQUAL_INT(0, counter);

	printf("Testing task manager with cron expression: %s\n", "0 * * * *");

	struct tm hour_later = {.tm_hour = 1};
	const time_t hour_later_time = mktime(&hour_later);
	task_manager->tick(hour_later_time);
	TEST_ASSERT_EQUAL_INT(1, counter);
}
