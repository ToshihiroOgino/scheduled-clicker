#include "alarm.h"

#include "hardware/uart.h"
#include "pico/time.h"
#include "stdio.h"
#include <cstring>
#include <time.h>

void init_alarm() { alarm_pool_init_default(); }

void set_alarm_at(int hour, int minute, int second,
                  std::function<void()> alarm_fn) {
	const auto now = time(nullptr);
	auto tm_now = localtime(&now);
	tm alarm_at = *tm_now;
	alarm_at.tm_hour = hour;
	alarm_at.tm_min = minute;
	alarm_at.tm_sec = second;

	// If the alarm time is earlier than the current time, set it for the next day
	const auto sec_of_day =
	    tm_now->tm_hour * 60 * 60 + tm_now->tm_min * 60 + tm_now->tm_sec;
	const auto alarm_sec_of_day = hour * 3600 + minute * 60 + second;
	const bool is_next_day = alarm_sec_of_day <= sec_of_day;

	const auto delay_sec =
	    mktime(&alarm_at) - now + (is_next_day ? 24 * 60 * 60 : 0);
	set_alarm_after(delay_sec * 1000, std::move(alarm_fn));
}

void set_alarm_after(int delay_ms, std::function<void()> alarm_fn) {
	absolute_time_t alarm_time = make_timeout_time_ms(delay_ms);

	// Heap-allocate so the function object outlives this call; the alarm
	// fires asynchronously, well after set_alarm_after()'s stack frame is gone.
	auto *fn_ptr = new std::function<void()>(std::move(alarm_fn));

	auto pool = alarm_pool_get_default();
	alarm_pool_add_alarm_at(
	    pool, alarm_time,
	    [](alarm_id_t id, void *userdata) -> int64_t {
		    // call the user-defined function
		    auto *fn = static_cast<std::function<void()> *>(userdata);
		    (*fn)();
		    delete fn;
		    return 0;
	    },
	    (void *)fn_ptr, true);
}

critical_section_t *__alarm_cs = nullptr;

void _init_critical_section_once() {
	if (__alarm_cs == nullptr) {
		__alarm_cs = new critical_section_t;
		critical_section_init(__alarm_cs);
	}
}
// A thread-safe printf function that can be called from an alarm callback
void safe_printf(const char *format, ...) {
	_init_critical_section_once();
	critical_section_enter_blocking(__alarm_cs);
	uart_write_blocking(uart_default, (const uint8_t *)format, strlen(format));
	critical_section_exit(__alarm_cs);
}
