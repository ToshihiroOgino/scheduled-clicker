#include "task.h"
#include <cstring>
#include <unity.h>

static int counter = 0;

void test_task_manager() {
  auto *task_manager = TaskManager::get_instance();
  TEST_ASSERT_NOT_NULL(task_manager);

  const std::string task1_name = "task1";
  const auto task1_callback = []() { counter++; };
  const auto task1 =
      task_manager->register_task(task1_name, "0 59 * * * *", task1_callback);
  TEST_ASSERT_EQUAL_STRING(task1_name.c_str(), task1->name.c_str());

  // tick() ignores gaps wider than __MAX_TICK_GAP_SEC, so the two ticks have to
  // sit as close together as the real one second timer would put them.
  struct tm before = {
      .tm_sec = 30, .tm_min = 58, .tm_hour = 0, .tm_mday = 1, .tm_year = 125};
  task_manager->tick(mktime(&before));
  TEST_ASSERT_EQUAL_INT(0, counter);

  struct tm after = before;
  after.tm_sec = 10;
  after.tm_min = 59;
  task_manager->tick(mktime(&after));
  TEST_ASSERT_EQUAL_INT(1, counter);

  // Invalid cron expression should not be panic
  const auto task2 =
      task_manager->register_task("task2", "invalid cron expr", task1_callback);
  TEST_ASSERT_NULL(task2);

  // Duplicate task name should not be allowed
  const auto task1_dupe =
      task_manager->register_task(task1_name, "0 59 * * * *", task1_callback);
  TEST_ASSERT_NULL(task1_dupe);
}
