#include "app.h"

#include "alarm.h"
#include "ir.h"
#include "util.h"
#include <hardware/watchdog.h>
#include <stdio.h>
#include <time.h>

#define TASK_EXECUTE_AT_HOUR 7

#define WATCHDOG_INTERVAL_MS 10000
#define WATCHDOG_UPDATE_INTERVAL_MS 5000

void _regular_task() {
  set_alarm_at(TASK_EXECUTE_AT_HOUR, 0, 0, []() {
    safe_printf("Regular task triggered!\n");
    const auto ir = IR::get_instance();
    for (int i = 0; i < 5; i++) {
      ir->play();
    }
    _regular_task();
  });
}

void register_regular_task() {
  while (true) {
    auto now_sec = time(nullptr);
    auto now = localtime(&now_sec);
    if (now->tm_year + 1900 >= 2026) {
      break;
    }
    printf("Waiting for SNTP sync...\n");
    sleep_ms(1000);
  }
  _regular_task();
  printf("Regular task registered for %02d:00:00\n", TASK_EXECUTE_AT_HOUR);
}

void _update_watchdog_task() {
  watchdog_update();
  set_alarm_after(WATCHDOG_UPDATE_INTERVAL_MS,
                  []() { _update_watchdog_task(); });
}

void init_watchdog() {
  alarm_pool_init_default();
  if (WATCHDOG_UPDATE_INTERVAL_MS >= WATCHDOG_INTERVAL_MS) {
    safe_printf("warning: WATCHDOG_INTERVAL_MS is smaller than "
                "WATCHDOG_UPDATE_INTERVAL_MS, watchdog will not be updated in "
                "time and will trigger a reboot!\n");
  }
  watchdog_enable(WATCHDOG_INTERVAL_MS, 1);
  _update_watchdog_task();
}
