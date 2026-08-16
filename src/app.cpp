#include "app.h"

#include "alarm.h"
#include <cassert>
#include <hardware/watchdog.h>

#define WATCHDOG_INTERVAL_MS 10000
#define WATCHDOG_UPDATE_INTERVAL_MS 5000

void feed_watchdog_periodically() {
  watchdog_update();
  set_alarm_after(WATCHDOG_UPDATE_INTERVAL_MS,
                  []() { feed_watchdog_periodically(); });
}

void init_watchdog() {
  static_assert(WATCHDOG_UPDATE_INTERVAL_MS < WATCHDOG_INTERVAL_MS);
  watchdog_enable(WATCHDOG_INTERVAL_MS, 1);
  feed_watchdog_periodically();
}
