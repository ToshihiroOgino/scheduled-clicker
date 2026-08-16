#include "util.h"

#define DEBUG_ENABLED 1

#if DEBUG_ENABLED
#include <cstring>
#include <hardware/uart.h>
#include <pico/critical_section.h>
#include <stdexcept>

static bool enabled = true;
static critical_section_t *alarm_cs = nullptr;
#endif

void init_safe_printf(bool enabled) {
#if DEBUG_ENABLED
  enabled = enabled;
  if (!enabled) {
    return;
  }
  alarm_cs = new critical_section_t;
  critical_section_init(alarm_cs);
#endif
}

void safe_printf(const char *format, ...) {
#if DEBUG_ENABLED
  if (!enabled) {
    return;
  }
  if (alarm_cs == nullptr) {
    throw std::runtime_error("safe_printf() called before init_safe_printf()");
  }
  critical_section_enter_blocking(alarm_cs);
  uart_write_blocking(uart_default, (const uint8_t *)format, strlen(format));
  critical_section_exit(alarm_cs);
#endif
}
