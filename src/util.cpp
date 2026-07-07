#include "util.h"

#include <cstring>
#include <hardware/uart.h>
#include <pico/critical_section.h>

static critical_section_t alarm_cs;

void init_safe_printf() { critical_section_init(&alarm_cs); }

void safe_printf(const char *format, ...) {
	critical_section_enter_blocking(&alarm_cs);
	uart_write_blocking(uart_default, (const uint8_t *)format, strlen(format));
	critical_section_exit(&alarm_cs);
}
