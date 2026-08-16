#include "util.h"

#define DEBUG_ENABLED 1

#if DEBUG_ENABLED
#include <hardware/uart.h>
#include <pico/critical_section.h>

static bool enabled = true;
static bool initialized = false;
static critical_section_t print_cs;

static void write_uart(std::string_view message) {
  uart_write_blocking(uart_default, (const uint8_t *)message.data(),
                      message.size());
}
#endif

void init_safe_printf(bool enable) {
#if DEBUG_ENABLED
  enabled = enable;
  if (!enabled || initialized) {
    return;
  }
  critical_section_init(&print_cs);
  initialized = true;
#endif
}

void safe_write(std::string_view message) {
#if DEBUG_ENABLED
  if (!enabled || message.empty()) {
    return;
  }
  if (!initialized) {
    // Called before init_safe_printf(). Write without serialising rather than
    // throwing, which would be fatal in the IRQ contexts this runs in.
    write_uart(message);
    return;
  }
  critical_section_enter_blocking(&print_cs);
  write_uart(message);
  critical_section_exit(&print_cs);
#endif
}
