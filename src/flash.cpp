#include "flash.h"

#include <pico/bootrom.h>
#include <pico/stdlib.h>
#include <stdio.h>
#include <vector>

// defined in linker script
const extern char __flash_binary_start;
// defined in linker script
const extern char __flash_binary_end;
const uintptr_t __flash_binary_start_ptr = (uintptr_t)&__flash_binary_start;
const uintptr_t __flash_binary_end_ptr = (uintptr_t)&__flash_binary_end;

#define ERASE_UNIT_SIZE (size_t)0x1000
#define WRITE_UNIT_SIZE (size_t)0x100
#define FLASH_STORAGE_BEGIN()                                                  \
	((uintptr_t)&__flash_binary_end +                                            \
	 (ERASE_UNIT_SIZE - (uintptr_t)&__flash_binary_end % ERASE_UNIT_SIZE))
#define FLASH_STORAGE_END()                                                    \
	((uintptr_t)&__flash_binary_start + PICO_FLASH_SIZE_BYTES)

#define FLASH_OP_FLAGS_BASE                                                    \
	((CFLASH_ASPACE_VALUE_RUNTIME << CFLASH_ASPACE_LSB) |                        \
	 (CFLASH_SECLEVEL_VALUE_NONSECURE << CFLASH_SECLEVEL_LSB))
#define FLASH_OP_FLAGS_WRITE                                                   \
	FLASH_OP_FLAGS_BASE | (CFLASH_OP_VALUE_PROGRAM << CFLASH_OP_LSB)
#define FLASH_OP_FLAGS_ERASE                                                   \
	FLASH_OP_FLAGS_BASE | (CFLASH_OP_VALUE_ERASE << CFLASH_OP_LSB)

void debug_print(const uintptr_t start, const uintptr_t end,
                 const char *label = nullptr);

uint32_t page_to_address(uint32_t page) {
	const auto first_page = FLASH_STORAGE_END() - ERASE_UNIT_SIZE;
	const auto page_offset = page * ERASE_UNIT_SIZE;
	return first_page - page_offset;
}

int read_flash(uint32_t page, uint8_t *buffer, size_t length) {
	const auto addr = page_to_address(page);
	if ((addr + length > FLASH_STORAGE_END()) || (addr + length < addr)) {
		return PICO_ERROR_INVALID_ARG;
	}
	memcpy(buffer, (const void *)addr, length);
	return 0;
}

int write_flash(uint32_t page, const uint8_t *data, size_t length) {
	const uint32_t size_bytes_write =
	    (length & ~(WRITE_UNIT_SIZE - 1)) + WRITE_UNIT_SIZE;
	const uint32_t size_bytes_erase =
	    (length & ~(ERASE_UNIT_SIZE - 1)) + ERASE_UNIT_SIZE;

	const auto addr = page_to_address(page);
	if (
	    // Check for out of bounds
	    (addr < FLASH_STORAGE_BEGIN()) ||
	    (addr + size_bytes_erase > FLASH_STORAGE_END()) ||
	    // Check for overflow
	    (addr + size_bytes_write < addr)) {
		return PICO_ERROR_INVALID_ARG;
	}

	std::vector<uint8_t> buffer(size_bytes_write, 0xff);
	memcpy(buffer.data(), data, length);

	const auto ints = save_and_disable_interrupts();
	rom_connect_internal_flash();
	rom_flash_exit_xip();

	int res =
	    rom_flash_op({FLASH_OP_FLAGS_ERASE}, addr, size_bytes_erase, nullptr);
	if (res != PICO_OK) {
		rom_flash_flush_cache();
		restore_interrupts(ints);
		return res;
	}

	res = rom_flash_op({FLASH_OP_FLAGS_WRITE}, addr, size_bytes_write,
	                   buffer.data());

	rom_flash_flush_cache();
	restore_interrupts(ints);

	return res;
}

void debug_print(const uintptr_t start, const uintptr_t end,
                 const char *label) {
	if (label != nullptr) {
		printf("--- debug_print(%s): 0x%08x to 0x%08x\n", label, start, end);
	} else {
		printf("--- debug_print: 0x%08x to 0x%08x\n", start, end);
	}
	printf("             ");
	for (int i = 0; i < 16; i++) {
		printf("%02x ", i);
	}
	printf(" Decoded Text\n");
	for (auto addr = start; addr < end; addr += 0x10) {
		printf("0x%08x:  ", addr);
		for (uintptr_t i = 0; i < 0x10; i++) {
			if (addr + i < end) {
				printf("%02x ", *(uint8_t *)(addr + i));
			} else {
				printf("   ");
			}
		}
		printf(" ");
		for (uintptr_t i = 0; i < 0x10 && addr + i < end; i++) {
			char c = *(char *)(addr + i);
			if (c >= 32 && c <= 126) {
				printf("%c", c);
			} else {
				printf(".");
			}
		}
		printf("\n");
	}
}

void print_flash_info() {
	uintptr_t start = __flash_binary_start_ptr;
	uintptr_t end = __flash_binary_end_ptr;
	const size_t erase_unit_size = 0x1000;
	uintptr_t safe_block_begin = end + (erase_unit_size - end % erase_unit_size);
	uintptr_t safe_block_end = start + PICO_FLASH_SIZE_BYTES;
	printf(
	    "Program end: 0x%08x, safe block begin: 0x%08x, safe block end: 0x%08x\n",
	    end, safe_block_begin, safe_block_end);

	printf("XIP_BASE: 0x%08x, XIP_END: 0x%08x\n", XIP_BASE, XIP_END);

	printf("Page 0 address: 0x%08x\n", page_to_address(0));

	const uint8_t *data1 = new uint8_t[4]{'T', 'E', 'S', 'T'};
	const auto write_addr = page_to_address(0);
	debug_print(write_addr, write_addr + 0x20, "Write Destination Address");
	write_flash(0, data1, sizeof(data1));
	debug_print(write_addr, write_addr + 0x20,
	            "After Write Destination Address (data1)");
}
