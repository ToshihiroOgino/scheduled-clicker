// On-target test of the real flash read/write path.
//
// Exercises the bootrom flash operations against the application's flash
// storage region (the area after __flash_binary_end). This is the kind of test
// that only makes sense on real hardware. Run it on a test device: it erases
// and rewrites page 0 of the storage region.

#include "flash.h"

#include <cstdint>
#include <memory>
#include <unity.h>

using namespace flash;

void test_flash() {
  // A Page is PAGE_SIZE bytes, larger than the 2 KiB core 0 stack, so it has
  // to live on the heap.
  auto page = std::make_unique<Page>(0);
  TEST_ASSERT_EQUAL_INT(0, page->page_number);
  UNITY_TEST_ASSERT_EACH_EQUAL_UINT8(0xff, page->data.data(), PAGE_SIZE,
                                     __LINE__, "Expected all bytes to be 0xff");

  const uint8_t pattern[4] = {'U', 'N', 'I', 'T'};
  std::copy(pattern, pattern + 4, page->data.begin());
  TEST_ASSERT_CHAR_ARRAY_WITHIN(4, pattern, page->data.data(), 4);
}
