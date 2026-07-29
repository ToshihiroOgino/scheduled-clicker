#ifndef POST_ROUTER_H_
#define POST_ROUTER_H_

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#define MAX_POST_PAYLOAD_SIZE 1024 * 4
#define NOT_FOUND_RESPONSE_URI "/404.html"

typedef std::function<void(const std::vector<uint8_t> &payload,
                           std::string &response_json)>
    post_handler_t;

extern const post_handler_t ir_send_handler;
extern const post_handler_t ir_record_handler;
extern const post_handler_t ir_delete_handler;
extern const post_handler_t task_create_handler;
extern const post_handler_t task_delete_handler;

extern const std::unordered_map<std::string, const post_handler_t>
    post_handlers;

#endif /* POST_ROUTER_H_ */
