// On-target test of the real flash read/write path.
//
// Exercises the bootrom flash operations against the application's flash
// storage region (the area after __flash_binary_end). This is the kind of test
// that only makes sense on real hardware. Run it on a test device: it erases
// and rewrites page 0 of the storage region.

#include "flash.h"

#include <cstdint>
#include <unity.h>

void test_flash_write_read_roundtrip(void) {
	const uint8_t pattern[4] = {'U', 'N', 'I', 'T'};

	// write_flash / read_flash return 0 (PICO_OK) on success.
	const int wr = write_flash(0, pattern, sizeof(pattern));
	TEST_ASSERT_EQUAL_INT(0, wr);

	uint8_t readback[4] = {0};
	const int rd = read_flash(0, readback, sizeof(readback));
	TEST_ASSERT_EQUAL_INT(0, rd);

	TEST_ASSERT_EQUAL_UINT8_ARRAY(pattern, readback, sizeof(pattern));
}
