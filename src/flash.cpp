#include "flash.h"

#include <pico/bootrom.h>
#include <pico/stdlib.h>
#include <stdexcept>
#include <stdio.h>

// defined in linker script
const extern char __flash_binary_start;
// defined in linker script
const extern char __flash_binary_end;
const uintptr_t __flash_binary_start_ptr = (uintptr_t)&__flash_binary_start;
const uintptr_t __flash_binary_end_ptr = (uintptr_t)&__flash_binary_end;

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

namespace flash {

// rom_flash_op() takes care of the whole unsafe part of a flash access: it
// takes the bootrom flash lock, disables interrupts through
// flash_safe_execute(), and leaves XIP restored and the cache flushed on
// return. Doing any of that here as well would break the XIP restore, and the
// caller would fault on the first instruction fetched after exit_xip.
static uint32_t writable_address(uint32_t page_number) {
  const auto addr = page_to_address(page_number);
  if ((addr < FLASH_STORAGE_BEGIN()) ||
      (addr + PAGE_SIZE > FLASH_STORAGE_END()) || (addr + PAGE_SIZE < addr)) {
    throw std::out_of_range("Page number out of range");
  }
  return addr;
}

Page::Page(uint32_t page_number) : page_number(page_number), data{} {
  std::fill(data.begin(), data.end(), 0xff);
}

Page Page::load(uint32_t page_number) {
  Page page(page_number);
  page.read();
  return page;
}

void Page::read() {
  const auto addr = writable_address(page_number);
  memcpy(data.data(), (const void *)(addr), PAGE_SIZE);
}

void Page::save() {
  const auto addr = writable_address(page_number);

  int res = rom_flash_op({FLASH_OP_FLAGS_ERASE}, addr, PAGE_SIZE, nullptr);
  if (res != PICO_OK) {
    throw std::runtime_error("Failed to erase flash page");
  }

  res = rom_flash_op({FLASH_OP_FLAGS_WRITE}, addr, PAGE_SIZE, data.data());
  if (res != PICO_OK) {
    throw std::runtime_error("Failed to write flash page");
  }
}

void Page::erase() {
  const auto addr = writable_address(page_number);

  const int res = rom_flash_op({FLASH_OP_FLAGS_ERASE}, addr, PAGE_SIZE, nullptr);
  if (res != PICO_OK) {
    throw std::runtime_error("Failed to erase flash page");
  }
}
} // namespace flash
