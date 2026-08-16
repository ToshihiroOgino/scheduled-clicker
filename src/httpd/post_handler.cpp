#include "post_router.h"

#include "ir.h"
#include <nlohmann/json.hpp>

using namespace std;
using namespace nlohmann;

#define STATUS_KEY "status"
#define STATUS_OK "ok"
#define STATUS_ERROR "error"

#define MESSAGE_KEY "message"

const string ok_res = json({{STATUS_KEY, STATUS_OK}}).dump();

basic_json<> *safe_parse_json(const vector<uint8_t> &payload) {
  try {
    return new json(json::parse(payload));
  } catch (const std::exception &e) {
    return nullptr;
  }
}

const post_handler_t ir_send_handler = [](const vector<uint8_t> &payload,
                                          string &response_json) {
  const auto payload_str = string(payload.begin(), payload.end());
  printf("Payload: %s\n", payload_str.c_str());
  const auto j = json::parse(payload);
  for (const auto &[key, value] : j.items()) {
    printf("Key: %s, Value: %s\n", key.c_str(), value.dump().c_str());
  }
  response_json = ok_res;
};

const post_handler_t ir_record_handler = [](const vector<uint8_t> &payload,
                                            string &response_json) {
  const auto ir = IR::get_instance();
  const auto arg_json = safe_parse_json(payload);
  if (arg_json == nullptr) {
    response_json = json({{STATUS_KEY, STATUS_ERROR},
                          {MESSAGE_KEY, "Invalid JSON payload"}})
                        .dump();
    return;
  }

  const auto name = (*arg_json)["name"].get<string>();
  if (name.empty()) {
    response_json = json({{STATUS_KEY, STATUS_ERROR},
                          {MESSAGE_KEY, "Missing name parameter"}})
                        .dump();
    return;
  }

  const auto res = ir->record_signal(name);
  if (res != IrResult::OK) {
    response_json = json({{STATUS_KEY, STATUS_ERROR},
                          {MESSAGE_KEY, "Failed to record signal"},
                          {"error_code", to_string(res)}})
                        .dump();
    return;
  }
  response_json = json({{STATUS_KEY, STATUS_OK},
                        {MESSAGE_KEY, "Signal recorded successfully"}})
                      .dump();
};

const post_handler_t ir_delete_handler = [](const vector<uint8_t> &payload,
                                            string &response_json) {
  response_json = ok_res;
};

const post_handler_t task_create_handler = [](const vector<uint8_t> &payload,
                                              string &response_json) {
  response_json = ok_res;
};

const post_handler_t task_delete_handler = [](const vector<uint8_t> &payload,
                                              string &response_json) {
  response_json = ok_res;
};

const std::unordered_map<std::string, const post_handler_t> post_handlers = {
    {"/api/ir/send", ir_send_handler},
    {"/api/ir/record", ir_record_handler},
    {"/api/ir/delete", ir_delete_handler},
    {"/api/task/create", task_create_handler},
    {"/api/task/delete", task_delete_handler},
};
