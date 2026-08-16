#ifndef IR_H_
#define IR_H_

#include <array>
#include <map>
#include <pico/sync.h>
#include <pico/types.h>
#include <string>
#include <vector>

#define __RECORD_TIMEOUT_CHECK_INTERVAL_MS 100
#define __RECORD_TIMEOUT_US (5000 * 1000)
#define __MAX_RECORD_TOTAL_DURATION_US (500 * 1000)
#define __MAX_SIGNAL_DATA_LEN 256
#define __MAX_RECORD_ENTRYS 12

#define __IR_PWM_PIN 15
#define __IR_SENSOR_PIN 16

typedef struct signal_record_buffer {
  semaphore_t done;
  uint pin;
  uint64_t begin_at;
  uint64_t data[__MAX_SIGNAL_DATA_LEN];
  uint data_len;
  uint edge_count;
} __signal_record_buffer_t;

enum class IrResult {
  OK,
  ERR_DUPE_NAME,
  ERR_TIMEOUT,
  ERR_NOT_FOUND,
  ERR_TOO_MANY_EDGES,
  ERR_ENTRY_ALREADY_FULL,
};
std::string to_string(IrResult res);

/**
 * \brief Kind of the deferred IR operation.
 */
enum class IrRequestType {
  NONE,
  RECORD,
  PLAY,
  DELETE,
};
std::string to_string(IrRequestType type);

class IR {
private:
  const uint sensor_pin;
  const uint pwm_pin;
  const uint pwm_slice;
  const uint pwm_wrap;
  std::map<std::string, std::vector<uint32_t>> signal_data_map;
  /// Guards the entries of signal_data_map against readers running in an IRQ
  /// context. Only the mutations need it: every write happens in the main loop.
  mutable critical_section_t data_cs;
  mutable critical_section_t req_cs;
  IrRequestType pending_type = IrRequestType::NONE;
  std::string pending_name;
  IrRequestType last_type = IrRequestType::NONE;
  IrResult last_result = IrResult::OK;
  IR();
  ~IR();

public:
  IR(const IR &) = delete;
  IR &operator=(const IR &) = delete;
  /**
   * \brief Get the singleton instance of the IR class. If not exists, it
   * create a new instance.
   * \return A pointer to the IR instance
   */
  static IR *get_instance();
  IrResult record_signal(const std::string &name);
  IrResult play_signal(const std::string &name);
  IrResult delete_signal(const std::string &name);
  /**
   * \brief Names of the recorded signals. Safe to call from an lwIP callback.
   */
  std::vector<std::string> list_signals() const;
  /**
   * \brief Queue an IR operation to be executed by the main loop.
   * \return false if another request is still pending
   */
  bool request(IrRequestType type, const std::string &name);
  /**
   * \brief Execute the pending request, if any. Must be called from the main
   * loop only, since it blocks for the whole duration of the operation.
   */
  void process_pending();
  IrRequestType get_last_request() const;
  IrResult get_last_result() const;
  /**
   * \brief Insert a signal read back from flash. Startup only: unlike
   * record_signal() it does not write the signal to storage.
   * \return false if the store is full or the name is already taken
   */
  bool restore_signal(const std::string &name, std::vector<uint32_t> edges);
};

#endif /* IR_H_ */
