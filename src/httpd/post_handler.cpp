#include "post_router.h"

#include <nlohmann/json.hpp>

const post_handler_t ir_send_handler = [](const std::vector<uint8_t> &payload,
                                          std::string &response_body) {
	const auto payload_str = std::string(payload.begin(), payload.end());
	printf("Payload: %s\n", payload_str.c_str());
	const auto j = nlohmann::json::parse(payload);
	for (const auto &[key, value] : j.items()) {
		printf("Key: %s, Value: %s\n", key.c_str(), value.dump().c_str());
	}
	response_body = "{\"status\": \"ok\"}";
};

const post_handler_t ir_record_handler = [](const std::vector<uint8_t> &payload,
                                            std::string &response_body) {
	response_body = "{\"status\": \"ok\"}";
};

const post_handler_t ir_delete_handler = [](const std::vector<uint8_t> &payload,
                                            std::string &response_body) {
	response_body = "{\"status\": \"ok\"}";
};

const post_handler_t task_create_handler =
    [](const std::vector<uint8_t> &payload, std::string &response_body) {
	    response_body = "{\"status\": \"ok\"}";
    };

const post_handler_t task_delete_handler =
    [](const std::vector<uint8_t> &payload, std::string &response_body) {
	    response_body = "{\"status\": \"ok\"}";
    };
