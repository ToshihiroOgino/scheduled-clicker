#include "post_router.h"

#include "app.h"
#include <nlohmann/json.hpp>
#include <optional>

using namespace std;
using namespace nlohmann;

#define STATUS_KEY "status"
#define STATUS_OK "ok"
#define STATUS_ACCEPTED "accepted"
#define STATUS_ERROR "error"

#define MESSAGE_KEY "message"
#define TASKS_KEY "tasks"
#define SIGNALS_KEY "signals"

#define NAME_KEY "name"
#define CRON_KEY "cron"
#define SIGNAL_NAME_KEY "signal_name"
#define REQUEST_KEY "request"

namespace {

/// Parse the request body. Never throws; returns nullopt for anything that is
/// not a JSON object.
optional<json> parse_payload(const vector<uint8_t> &payload) {
  auto parsed = json::parse(payload, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) {
    return nullopt;
  }
  return parsed;
}

/// \return false if the key is missing or does not hold a string
bool get_string(const json &j, const char *key, string &out) {
  const auto it = j.find(key);
  if (it == j.end() || !it->is_string()) {
    return false;
  }
  out = it->get<string>();
  return true;
}

const char *to_status_string(AppStatus status) {
  switch (status) {
  case AppStatus::OK:
    return STATUS_OK;
  case AppStatus::ACCEPTED:
    return STATUS_ACCEPTED;
  default:
    return STATUS_ERROR;
  }
}

string to_response_json(const app_result_t &result) {
  return json({{STATUS_KEY, to_status_string(result.status)},
               {MESSAGE_KEY, result.message}})
      .dump();
}

string bad_request(const string &message) {
  return json({{STATUS_KEY, STATUS_ERROR}, {MESSAGE_KEY, message}}).dump();
}

/// Build a handler for the endpoints whose payload is just {"name": "..."}.
post_handler_t make_name_handler(function<app_result_t(const string &)> usecase) {
  return [usecase](const vector<uint8_t> &payload, string &response_json) {
    const auto j = parse_payload(payload);
    if (!j.has_value()) {
      response_json = bad_request("invalid JSON payload");
      return;
    }
    string name;
    if (!get_string(*j, NAME_KEY, name)) {
      response_json = bad_request("missing or non-string \"" NAME_KEY "\"");
      return;
    }
    response_json = to_response_json(usecase(name));
  };
}

const post_handler_t task_create_handler = [](const vector<uint8_t> &payload,
                                              string &response_json) {
  const auto j = parse_payload(payload);
  if (!j.has_value()) {
    response_json = bad_request("invalid JSON payload");
    return;
  }
  string name, cron, signal_name;
  if (!get_string(*j, NAME_KEY, name)) {
    response_json = bad_request("missing or non-string \"" NAME_KEY "\"");
    return;
  }
  if (!get_string(*j, CRON_KEY, cron)) {
    response_json = bad_request("missing or non-string \"" CRON_KEY "\"");
    return;
  }
  if (!get_string(*j, SIGNAL_NAME_KEY, signal_name)) {
    response_json =
        bad_request("missing or non-string \"" SIGNAL_NAME_KEY "\"");
    return;
  }
  response_json = to_response_json(usecase::create_task(name, cron, signal_name));
};

const post_handler_t ir_list_handler = [](const vector<uint8_t> &payload,
                                          string &response_json) {
  (void)payload;
  response_json =
      json({{STATUS_KEY, STATUS_OK}, {SIGNALS_KEY, usecase::list_irs()}}).dump();
};

// The IR endpoints only queue their request, so this is where the outcome of
// the operation the main loop actually ran becomes visible.
const post_handler_t ir_status_handler = [](const vector<uint8_t> &payload,
                                            string &response_json) {
  (void)payload;
  const auto status = usecase::last_ir_status();
  response_json = json({{STATUS_KEY, status.ok ? STATUS_OK : STATUS_ERROR},
                        {REQUEST_KEY, status.request},
                        {MESSAGE_KEY, status.result}})
                      .dump();
};

const post_handler_t task_list_handler = [](const vector<uint8_t> &payload,
                                            string &response_json) {
  (void)payload;
  auto tasks = json::array();
  for (const auto &task : usecase::list_tasks()) {
    tasks.push_back({{NAME_KEY, task.name},
                     {CRON_KEY, task.cron_str},
                     {SIGNAL_NAME_KEY, task.signal_name}});
  }
  response_json = json({{STATUS_KEY, STATUS_OK}, {TASKS_KEY, tasks}}).dump();
};

} // namespace

const std::unordered_map<std::string, const post_handler_t> post_handlers = {
    {"/api/ir/send", make_name_handler(usecase::send_ir)},
    {"/api/ir/record", make_name_handler(usecase::record_ir)},
    {"/api/ir/delete", make_name_handler(usecase::delete_ir)},
    {"/api/ir/list", ir_list_handler},
    {"/api/ir/status", ir_status_handler},
    {"/api/task/create", task_create_handler},
    {"/api/task/delete", make_name_handler(usecase::delete_task)},
    {"/api/task/list", task_list_handler},
};
