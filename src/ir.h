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
  mutex_t mtx;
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
 *
 * Every operation that touches the signal store goes through the request slot
 * so that it is executed from the main loop instead of an IRQ context.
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
  const std::array<int, 136> signal_data = {
      0,      9004,   13482,  14074,  14611,  15202,  16861,  17478,  17989,
      18605,  20239,  20830,  22490,  23081,  23618,  24209,  24746,  25337,
      26995,  27587,  29246,  29863,  30374,  30965,  32624,  33242,  33753,
      34343,  34880,  35471,  36007,  36599,  38257,  38873,  39385,  39978,
      40511,  41104,  41640,  42231,  43889,  44482,  45018,  45608,  46145,
      46737,  47274,  47864,  48401,  48991,  49528,  50118,  51777,  52371,
      54028,  54620,  55155,  55748,  57405,  57998,  59656,  60248,  61905,
      62498,  64157,  64749,  66407,  66999,  107986, 116997, 121472, 122066,
      122601, 123193, 124850, 125443, 125979, 126572, 128228, 128822, 130479,
      131073, 131608, 132200, 132735, 133327, 134985, 135578, 137236, 137828,
      138363, 138956, 140614, 141206, 141742, 142334, 142870, 143462, 143998,
      144589, 146248, 146840, 147375, 147968, 148503, 149095, 149630, 150223,
      151880, 152472, 153009, 153601, 154136, 154729, 155264, 155856, 156391,
      156983, 157518, 158111, 159769, 160362, 162020, 162611, 163147, 163739,
      165398, 165989, 167648, 168240, 169898, 170491, 172150, 172742, 174400,
      174993};
  // Only ever touched from the main loop, via process_pending(), so it needs
  // no lock of its own.
  std::map<std::string, std::vector<uint32_t>> signal_data_map;
  // Hand-off slot between the request side (may run in an IRQ context) and
  // process_pending() (runs in the main loop). A critical section rather than a
  // mutex because request() must never block.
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
  /**
   * \brief Play the IR signal
   * \return The number of state changes that were not played due to timing
   * issues
   */
  int play();
  /**
   * The three operations below block for as long as the signal takes (up to
   * __RECORD_TIMEOUT_US for a recording) and touch signal_data_map without any
   * lock. Call them from the main loop only -- everywhere else goes through
   * request(). Calling them from an IRQ stalls the network stack.
   */
  IrResult record_signal(const std::string &name);
  IrResult play_signal(const std::string &name);
  IrResult delete_signal(const std::string &name);
  /**
   * \brief Queue an IR operation to be executed by the main loop.
   *
   * Safe to call from any context including an IRQ handler: it never touches
   * the signal store nor the class mutex, so it cannot block behind a running
   * record (up to __RECORD_TIMEOUT_US). The name is not validated here; that
   * happens in process_pending().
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
  // std::vector<uint8_t> signal_data_to_bytes();
  struct serialized_signal_data {
    std::vector<uint32_t> data;
  };
  serialized_signal_data signal_data_to_bytes();
  void load_signal_data_from_bytes(const std::vector<uint8_t> &data);
};

#endif /* IR_H_ */
