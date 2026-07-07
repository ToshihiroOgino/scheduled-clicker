#ifndef FLASH_H_
#define FLASH_H_

#include <pico/stdlib.h>
#include <stdio.h>

void print_flash_info() {
	extern char __flash_binary_start; // defined in linker script
	extern char __flash_binary_end;   // defined in linker script

	uintptr_t start = (uintptr_t)&__flash_binary_start;
	uintptr_t end = (uintptr_t)&__flash_binary_end;
	const size_t erase_unit_size = 0x1000;
	uintptr_t safe_block_begin = end + (erase_unit_size - end % erase_unit_size);
	uintptr_t safe_block_end = start + PICO_FLASH_SIZE_BYTES - 1;
	printf(
	    "Program end: 0x%08x, safe block begin: 0x%08x, safe block end: 0x%08x\n",
	    end, safe_block_begin, safe_block_end);
}

#endif /* FLASH_H_ */
