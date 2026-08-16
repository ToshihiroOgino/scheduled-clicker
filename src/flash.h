#ifndef FLASH_H_
#define FLASH_H_

#include <array>
#include <pico/types.h>

namespace flash {

#define ERASE_UNIT_SIZE (size_t)0x1000
#define WRITE_UNIT_SIZE (size_t)0x100

#define PAGE_SIZE ERASE_UNIT_SIZE

/**
 * \brief One erase unit of the flash storage region, mirrored in RAM.
 *
 * A Page holds a full PAGE_SIZE buffer, which is larger than the default 2 KiB
 * core 0 stack, so instances must be heap allocated.
 */
class Page {
public:
  uint32_t page_number;
  /// Aligned so that records can be overlaid on the buffer with a cast.
  alignas(uint32_t) std::array<uint8_t, PAGE_SIZE> data;

  Page(uint32_t page_number);

  static Page load(uint32_t page_number);
  /// Refill data with the current flash content.
  void read();
  /// Erase the page and program data into it.
  void save();
  /// Erase the page, leaving every byte at 0xff.
  void erase();
};

}; // namespace flash

#endif /* FLASH_H_ */
