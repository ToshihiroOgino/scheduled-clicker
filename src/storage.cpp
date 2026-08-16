#include "storage.h"

#include "app.h"
#include "flash.h"
#include "ir.h"
#include "task.h"
#include "util.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <hardware/sync.h>
#include <memory>
#include <pico/time.h>

// Flash pages, numbered from the end of the flash device downwards (see
// page_to_address()). Anchoring at the end keeps the layout independent of the
// application binary size.
#define STORAGE_TASKS_PAGE_A 0
#define STORAGE_TASKS_PAGE_B 1
#define STORAGE_SIGNAL_PAGE_BASE 2
#define STORAGE_SIGNAL_SLOTS __MAX_RECORD_ENTRYS

#define STORAGE_MAGIC 0x4b4c4353u // "SCLK"
#define STORAGE_VERSION 1

/// Coalesces bursts of task edits into a single flash write.
#define STORAGE_TASK_FLUSH_DELAY_MS 500
/// Backoff after a failed write. Long enough that a permanently broken flash
/// does not spend a tenth of the time with interrupts disabled.
#define STORAGE_TASK_RETRY_DELAY_MS 5000

namespace {

enum class RecordKind : uint16_t {
  SIGNAL = 1,
  TASKS = 2,
};

typedef struct __record_header {
  uint32_t magic;
  uint16_t version;
  uint16_t kind;
  /// Only meaningful for the task store, where two pages are alternated.
  uint32_t seq;
  uint32_t payload_len;
  uint32_t crc32;
} record_header_t;

typedef struct __signal_payload {
  char name[STORAGE_MAX_NAME_LEN + 1];
  uint16_t edge_count;
  uint16_t reserved;
} signal_payload_t;

typedef struct __task_entry {
  char name[STORAGE_MAX_NAME_LEN + 1];
  char cron_str[STORAGE_MAX_CRON_LEN + 1];
  char signal_name[STORAGE_MAX_NAME_LEN + 1];
} task_entry_t;

constexpr size_t PAYLOAD_OFFSET = sizeof(record_header_t);
constexpr size_t PAYLOAD_CAPACITY = PAGE_SIZE - PAYLOAD_OFFSET;

static_assert(sizeof(signal_payload_t) +
                  __MAX_SIGNAL_DATA_LEN * sizeof(uint32_t) <=
              PAYLOAD_CAPACITY);
static_assert(sizeof(task_entry_t) * __MAX_TASKS <= PAYLOAD_CAPACITY);

std::array<std::string, STORAGE_SIGNAL_SLOTS> slot_names;

// mark_tasks_dirty() is reachable from an IRQ context, so these two are guarded
// by disabling interrupts rather than by a critical section: this is a single
// core application, and unlike a critical section it needs no initialization,
// which keeps the use cases usable without init() (as in the on-target tests).
bool tasks_dirty = false;
absolute_time_t tasks_flush_at = nil_time;
/// Set while init() replays the stored records, so restoring a task does not
/// immediately mark the store dirty again.
bool loading = false;

void arm_flush(uint32_t delay_ms) {
  const uint32_t save = save_and_disable_interrupts();
  tasks_dirty = true;
  tasks_flush_at = make_timeout_time_ms(delay_ms);
  restore_interrupts(save);
}

uint32_t crc32(const uint8_t *data, size_t len) {
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0);
    }
  }
  return ~crc;
}

std::unique_ptr<flash::Page> read_page(uint32_t page_number) {
  auto page = std::make_unique<flash::Page>(page_number);
  page->read();
  return page;
}

const record_header_t *valid_header(const flash::Page &page, RecordKind kind) {
  const auto *header =
      reinterpret_cast<const record_header_t *>(page.data.data());
  if (header->magic != STORAGE_MAGIC || header->version != STORAGE_VERSION ||
      header->kind != static_cast<uint16_t>(kind) ||
      header->payload_len > PAYLOAD_CAPACITY) {
    return nullptr;
  }
  if (crc32(page.data.data() + PAYLOAD_OFFSET, header->payload_len) !=
      header->crc32) {
    return nullptr;
  }
  return header;
}

void fill_header(flash::Page &page, RecordKind kind, uint32_t seq,
                 size_t payload_len) {
  auto *header = reinterpret_cast<record_header_t *>(page.data.data());
  header->magic = STORAGE_MAGIC;
  header->version = STORAGE_VERSION;
  header->kind = static_cast<uint16_t>(kind);
  header->seq = seq;
  header->payload_len = payload_len;
  header->crc32 = crc32(page.data.data() + PAYLOAD_OFFSET, payload_len);
}

void store_string(char *dest, size_t dest_size, const std::string &value) {
  memset(dest, 0, dest_size);
  memcpy(dest, value.data(), std::min(value.size(), dest_size - 1));
}

/// \return the length of a NUL terminated string, or npos when the field is not
/// terminated (a corrupt record that passed the CRC check).
size_t field_length(const char *field, size_t field_size) {
  const void *end = memchr(field, '\0', field_size);
  if (end == nullptr) {
    return std::string::npos;
  }
  return static_cast<const char *>(end) - field;
}

int find_slot(const std::string &name) {
  for (size_t i = 0; i < slot_names.size(); i++) {
    if (slot_names[i] == name) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

int find_free_slot() {
  for (size_t i = 0; i < slot_names.size(); i++) {
    if (slot_names[i].empty()) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

void load_signals() {
  auto *ir = IR::get_instance();
  for (size_t slot = 0; slot < slot_names.size(); slot++) {
    std::unique_ptr<flash::Page> page;
    try {
      page = read_page(STORAGE_SIGNAL_PAGE_BASE + slot);
    } catch (const std::exception &e) {
      safe_printf("storage: cannot read signal slot {}: {}\n", slot, e.what());
      continue;
    }

    const auto *header = valid_header(*page, RecordKind::SIGNAL);
    if (header == nullptr) {
      continue;
    }
    const auto *payload =
        reinterpret_cast<const signal_payload_t *>(page->data.data() +
                                                   PAYLOAD_OFFSET);
    const auto name_len = field_length(payload->name, sizeof(payload->name));
    const size_t expected_len =
        sizeof(signal_payload_t) + payload->edge_count * sizeof(uint32_t);
    if (name_len == std::string::npos || name_len == 0 ||
        payload->edge_count == 0 ||
        payload->edge_count > __MAX_SIGNAL_DATA_LEN ||
        header->payload_len != expected_len) {
      safe_printf("storage: signal slot {} is malformed, skipping\n", slot);
      continue;
    }

    const auto *edges = reinterpret_cast<const uint32_t *>(
        page->data.data() + PAYLOAD_OFFSET + sizeof(signal_payload_t));
    const std::string name(payload->name, name_len);
    if (!ir->restore_signal(name,
                            std::vector<uint32_t>(edges,
                                                  edges + payload->edge_count))) {
      safe_printf("storage: cannot restore signal '{}'\n", name);
      continue;
    }
    slot_names[slot] = name;
  }
}

/// Page currently holding the newest task record. The next write targets the
/// other one, so an interrupted write never destroys the previous state.
uint32_t active_tasks_page = STORAGE_TASKS_PAGE_B;
uint32_t tasks_seq = 0;

void load_tasks() {
  std::unique_ptr<flash::Page> page_a, page_b;
  try {
    page_a = read_page(STORAGE_TASKS_PAGE_A);
    page_b = read_page(STORAGE_TASKS_PAGE_B);
  } catch (const std::exception &e) {
    safe_printf("storage: cannot read the task store: {}\n", e.what());
    return;
  }

  const auto *header_a = valid_header(*page_a, RecordKind::TASKS);
  const auto *header_b = valid_header(*page_b, RecordKind::TASKS);

  const flash::Page *page = nullptr;
  const record_header_t *header = nullptr;
  if (header_a != nullptr && header_b != nullptr) {
    // Signed difference so the choice survives a sequence number wrap.
    const bool a_is_newer =
        static_cast<int32_t>(header_a->seq - header_b->seq) >= 0;
    page = a_is_newer ? page_a.get() : page_b.get();
    header = a_is_newer ? header_a : header_b;
  } else if (header_a != nullptr) {
    page = page_a.get();
    header = header_a;
  } else if (header_b != nullptr) {
    page = page_b.get();
    header = header_b;
  } else {
    return;
  }

  active_tasks_page = page->page_number;
  tasks_seq = header->seq;

  const auto count = header->payload_len / sizeof(task_entry_t);
  if (header->payload_len % sizeof(task_entry_t) != 0 || count > __MAX_TASKS) {
    safe_printf("storage: task store is malformed, skipping\n");
    return;
  }

  const auto *entries =
      reinterpret_cast<const task_entry_t *>(page->data.data() + PAYLOAD_OFFSET);
  for (size_t i = 0; i < count; i++) {
    const auto &entry = entries[i];
    const auto name_len = field_length(entry.name, sizeof(entry.name));
    const auto cron_len = field_length(entry.cron_str, sizeof(entry.cron_str));
    const auto signal_len =
        field_length(entry.signal_name, sizeof(entry.signal_name));
    if (name_len == std::string::npos || cron_len == std::string::npos ||
        signal_len == std::string::npos) {
      safe_printf("storage: task entry {} is malformed, skipping\n", i);
      continue;
    }
    const auto result = usecase::create_task(
        std::string(entry.name, name_len),
        std::string(entry.cron_str, cron_len),
        std::string(entry.signal_name, signal_len));
    if (result.status != AppStatus::OK) {
      safe_printf("storage: cannot restore task '{}': {}\n",
                  std::string(entry.name, name_len), result.message);
    }
  }
}

bool save_tasks() {
  const uint32_t target_page = active_tasks_page == STORAGE_TASKS_PAGE_A
                                   ? STORAGE_TASKS_PAGE_B
                                   : STORAGE_TASKS_PAGE_A;

  // The allocations belong inside the try as well: this runs from app_poll(),
  // where an escaping bad_alloc would take main() down with it.
  try {
    const auto tasks = TaskManager::get_instance()->list_tasks();
    auto page = std::make_unique<flash::Page>(target_page);
    auto *entries =
        reinterpret_cast<task_entry_t *>(page->data.data() + PAYLOAD_OFFSET);

    size_t count = 0;
    for (const auto &task : tasks) {
      if (count >= __MAX_TASKS) {
        safe_printf("storage: more than {} tasks, '{}' is not persisted\n",
                    __MAX_TASKS, task.name);
        break;
      }
      if (task.name.size() > STORAGE_MAX_NAME_LEN ||
          task.cron_str.size() > STORAGE_MAX_CRON_LEN ||
          task.signal_name.size() > STORAGE_MAX_NAME_LEN) {
        safe_printf("storage: task '{}' does not fit a record, not persisted\n",
                    task.name);
        continue;
      }
      store_string(entries[count].name, sizeof(entries[count].name), task.name);
      store_string(entries[count].cron_str, sizeof(entries[count].cron_str),
                   task.cron_str);
      store_string(entries[count].signal_name,
                   sizeof(entries[count].signal_name), task.signal_name);
      count++;
    }

    fill_header(*page, RecordKind::TASKS, tasks_seq + 1,
                count * sizeof(task_entry_t));
    page->save();
  } catch (const std::exception &e) {
    safe_printf("storage: cannot write the task store: {}\n", e.what());
    return false;
  }

  tasks_seq++;
  active_tasks_page = target_page;
  return true;
}

} // namespace

namespace storage {

void init() {
  loading = true;
  load_signals();
  load_tasks();
  loading = false;

  safe_printf("storage: restored {} signal(s), {} task(s)\n",
              IR::get_instance()->list_signals().size(),
              TaskManager::get_instance()->list_tasks().size());
}

void poll() {
  bool flush = false;
  const uint32_t save = save_and_disable_interrupts();
  if (tasks_dirty && time_reached(tasks_flush_at)) {
    tasks_dirty = false;
    flush = true;
  }
  restore_interrupts(save);

  if (flush && !save_tasks()) {
    // Keep the request pending: the API already answered OK, so dropping it
    // here would lose the task list for good.
    arm_flush(STORAGE_TASK_RETRY_DELAY_MS);
  }
}

bool save_signal(const std::string &name, const std::vector<uint32_t> &edges) {
  if (name.empty() || name.size() > STORAGE_MAX_NAME_LEN || edges.empty() ||
      edges.size() > __MAX_SIGNAL_DATA_LEN) {
    return false;
  }

  int slot = find_slot(name);
  if (slot < 0) {
    slot = find_free_slot();
  }
  if (slot < 0) {
    safe_printf("storage: no free slot for signal '{}'\n", name);
    return false;
  }

  try {
    auto page = std::make_unique<flash::Page>(STORAGE_SIGNAL_PAGE_BASE + slot);
    auto *payload =
        reinterpret_cast<signal_payload_t *>(page->data.data() + PAYLOAD_OFFSET);
    memset(payload, 0, sizeof(*payload));
    store_string(payload->name, sizeof(payload->name), name);
    payload->edge_count = static_cast<uint16_t>(edges.size());
    memcpy(page->data.data() + PAYLOAD_OFFSET + sizeof(signal_payload_t),
           edges.data(), edges.size() * sizeof(uint32_t));
    fill_header(*page, RecordKind::SIGNAL, 0,
                sizeof(signal_payload_t) + edges.size() * sizeof(uint32_t));
    page->save();
  } catch (const std::exception &e) {
    safe_printf("storage: cannot write signal '{}': {}\n", name, e.what());
    return false;
  }

  slot_names[slot] = name;
  return true;
}

bool erase_signal(const std::string &name) {
  const int slot = find_slot(name);
  if (slot < 0) {
    // Never made it to flash (the write at record time failed), so the caller
    // already has what it asked for.
    return true;
  }

  try {
    auto page = std::make_unique<flash::Page>(STORAGE_SIGNAL_PAGE_BASE + slot);
    page->erase();
  } catch (const std::exception &e) {
    safe_printf("storage: cannot erase signal '{}': {}\n", name, e.what());
    return false;
  }

  slot_names[slot].clear();
  return true;
}

void mark_tasks_dirty() {
  if (loading) {
    return;
  }
  arm_flush(STORAGE_TASK_FLUSH_DELAY_MS);
}

} // namespace storage
