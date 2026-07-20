#ifndef FLASH_H_
#define FLASH_H_

#include <pico/stdlib.h>

int read_flash(uint32_t page, uint8_t *buffer, size_t length);
int write_flash(uint32_t page, const uint8_t *data, size_t length);

void print_flash_info();

#endif /* FLASH_H_ */
