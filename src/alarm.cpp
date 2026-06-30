#include "alarm.h"

#include "pico/time.h"
#include "stdio.h"

void init_alarm() { alarm_pool_init_default(); }

void try_alarm() {
	alarm_pool_t *pool = alarm_pool_get_default();
	const auto id = alarm_pool_add_alarm_in_ms(
	    pool, 1000,
	    [](alarm_id_t id, void *user_data) -> int64_t {
		    printf("Alarm triggered!\n");
		    return 0; // Return 0 to not reschedule the alarm
	    },
	    nullptr, true);
}
