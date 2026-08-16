#ifndef STORAGE_H_
#define STORAGE_H_

#include <cstdint>
#include <string>
#include <vector>

/// Longest signal name / task name that fits in a stored record.
#define STORAGE_MAX_NAME_LEN 31
/// Longest cron expression that fits in a stored task record.
#define STORAGE_MAX_CRON_LEN 63

/**
 * \brief Persistence of the recorded IR signals and the registered tasks in the
 * flash region above the application binary.
 *
 * Every function here except mark_tasks_dirty() ends up erasing or programming
 * flash, which keeps interrupts disabled for tens of milliseconds. They must
 * therefore run from the main loop only, never from an lwIP callback, an alarm,
 * or while the IR driver is recording or replaying a signal.
 */
namespace storage {

/**
 * \brief Restore the persisted signals and tasks. Call once from main(), before
 * the task tick timer is started.
 */
void init();

/**
 * \brief Perform the writes queued by mark_tasks_dirty(). Must be called from
 * the main loop only.
 */
void poll();

/**
 * \brief Write a signal to its slot, allocating a free one if the name is new.
 * \return false if no slot is free or the flash write failed
 */
bool save_signal(const std::string &name, const std::vector<uint32_t> &edges);

/**
 * \brief Drop the slot holding the named signal. Succeeds when there is no such
 * slot, so that a signal whose write failed can still be deleted.
 * \return false if the erase failed
 */
bool erase_signal(const std::string &name);

/**
 * \brief Request the task store to be rewritten from the current TaskManager
 * contents. Safe to call from an IRQ context: the write itself is deferred to
 * poll().
 */
void mark_tasks_dirty();

} // namespace storage

#endif /* STORAGE_H_ */
