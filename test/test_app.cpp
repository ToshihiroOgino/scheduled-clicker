#include "app.h"
#include "ir.h"
#include <string>
#include <unity.h>

// The TaskManager singleton is shared with test_task.cpp, so these cases use
// their own task names and never assume the list is empty.
static bool list_contains(const std::vector<task_info_t> &tasks,
                          const std::string &name) {
  for (const auto &task : tasks) {
    if (task.name == name) {
      return true;
    }
  }
  return false;
}

static const task_info_t *find_task(const std::vector<task_info_t> &tasks,
                                    const std::string &name) {
  for (const auto &task : tasks) {
    if (task.name == name) {
      return &task;
    }
  }
  return nullptr;
}

void test_usecase_task() {
  const std::string task_name = "app_task";
  const std::string cron_str = "0 59 * * * *";
  const std::string signal_name = "app_signal";

  auto created = usecase::create_task(task_name, cron_str, signal_name);
  TEST_ASSERT_TRUE(created.status == AppStatus::OK);

  const auto tasks = usecase::list_tasks();
  const auto *listed = find_task(tasks, task_name);
  TEST_ASSERT_NOT_NULL(listed);
  TEST_ASSERT_EQUAL_STRING(cron_str.c_str(), listed->cron_str.c_str());
  TEST_ASSERT_EQUAL_STRING(signal_name.c_str(), listed->signal_name.c_str());

  // Duplicate name is rejected.
  const auto dupe = usecase::create_task(task_name, cron_str, signal_name);
  TEST_ASSERT_TRUE(dupe.status == AppStatus::ERR_DUPLICATED);

  // An invalid cron expression fails registration the same way.
  const auto bad_cron =
      usecase::create_task("app_task_bad", "invalid cron expr", signal_name);
  TEST_ASSERT_TRUE(bad_cron.status == AppStatus::ERR_DUPLICATED);

  // Empty arguments are rejected before reaching the TaskManager.
  TEST_ASSERT_TRUE(usecase::create_task("", cron_str, signal_name).status ==
                   AppStatus::ERR_INVALID_ARG);
  TEST_ASSERT_TRUE(usecase::create_task(task_name, "", signal_name).status ==
                   AppStatus::ERR_INVALID_ARG);
  TEST_ASSERT_TRUE(usecase::create_task(task_name, cron_str, "").status ==
                   AppStatus::ERR_INVALID_ARG);
  TEST_ASSERT_TRUE(usecase::delete_task("").status ==
                   AppStatus::ERR_INVALID_ARG);

  const auto deleted = usecase::delete_task(task_name);
  TEST_ASSERT_TRUE(deleted.status == AppStatus::OK);
  TEST_ASSERT_FALSE(list_contains(usecase::list_tasks(), task_name));

  // Deleting it twice reports the second attempt as not found.
  TEST_ASSERT_TRUE(usecase::delete_task(task_name).status ==
                   AppStatus::ERR_NOT_FOUND);
}

void test_usecase_ir_queue() {
  // No such signal is recorded, so process_pending() returns immediately
  // instead of driving the PWM.
  const std::string signal_name = "app_missing_signal";

  TEST_ASSERT_TRUE(usecase::send_ir("").status == AppStatus::ERR_INVALID_ARG);

  const auto first = usecase::send_ir(signal_name);
  TEST_ASSERT_TRUE(first.status == AppStatus::ACCEPTED);

  // The slot holds one request at a time.
  const auto second = usecase::send_ir(signal_name);
  TEST_ASSERT_TRUE(second.status == AppStatus::ERR_BUSY);

  app_poll();

  const auto third = usecase::send_ir(signal_name);
  TEST_ASSERT_TRUE(third.status == AppStatus::ACCEPTED);

  app_poll();
  TEST_ASSERT_TRUE(IR::get_instance()->get_last_request() ==
                   IrRequestType::PLAY);
  TEST_ASSERT_TRUE(IR::get_instance()->get_last_result() ==
                   IrResult::ERR_NOT_FOUND);
}
