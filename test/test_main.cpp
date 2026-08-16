// On-target Unity test runner.
//
// Boots the Pico, waits for the USB serial monitor to attach, then runs every
// registered test and prints the Unity summary. Flash the resulting .uf2 and
// open the USB-CDC serial port to read the results.

#include "util.h"
#include <pico/stdlib.h>
#include <stdio.h>
#include <unity.h>


// Test cases, defined in the sibling translation units.
void test_sanity_addition();
void test_flash();
void test_task_manager();
void test_usecase_task();
void test_usecase_ir_queue();

// Unity requires these two hooks; they run before/after every test case.
void setUp(void) {}
void tearDown(void) {}

int main() {
  stdio_init_all();
  init_safe_printf(false);

  // Give the host time to enumerate and open the USB-CDC serial port so the
  // first lines of output are not lost.
  sleep_ms(3000);

  printf("\n===== scheduled-clicker on-target tests =====\n");

  UNITY_BEGIN();
  RUN_TEST(test_sanity_addition);
  RUN_TEST(test_flash);
  RUN_TEST(test_task_manager);
  RUN_TEST(test_usecase_task);
  RUN_TEST(test_usecase_ir_queue);
  const int failures = UNITY_END();

  printf("===== done (failures=%d) =====\n", failures);

  // Halt here so the results stay readable on the serial monitor.
  while (true) {
    tight_loop_contents();
  }

  return failures;
}
