#ifndef FLASH_H_
#define FLASH_H_

#include <array>
#include <pico/types.h>

namespace flash {

#define ERASE_UNIT_SIZE (size_t)0x1000
#define WRITE_UNIT_SIZE (size_t)0x100

#define PAGE_SIZE ERASE_UNIT_SIZE

class Page {
public:
  uint32_t page_number;
  std::array<uint8_t, PAGE_SIZE> data;

  Page(uint32_t page_number);

  static Page load(uint32_t page_number);
  void save();
};

// int read_flash(uint32_t page, uint8_t *buffer, size_t length);
// int write_flash(uint32_t page, const uint8_t *data, size_t length);
}; // namespace flash

#endif /* FLASH_H_ */
