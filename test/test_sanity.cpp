// Minimal test proving the Unity harness itself runs on-target.

#include <unity.h>

void test_sanity_addition() { TEST_ASSERT_EQUAL_INT(2, 1 + 1); }
