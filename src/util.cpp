#include "util.h"

#include <stdexcept>
#include <stdio.h>

#ifdef DEBUG_ENABLED
#include <cstring>
#include <hardware/uart.h>
#include <pico/critical_section.h>
static critical_section_t alarm_cs = nullptr;
#endif

void init_safe_printf() {
#if DEBUG_ENABLED
	critical_section_init(&alarm_cs);
#endif
}

void safe_printf(const char *format, ...) {
#if DEBUG_ENABLED
	if (alarm_cs == nullptr) {
		throw std::runtime_error("safe_printf() called before init_safe_printf()");
	}
	critical_section_enter_blocking(&alarm_cs);
	uart_write_blocking(uart_default, (const uint8_t *)format, strlen(format));
	critical_section_exit(&alarm_cs);
#endif
}
