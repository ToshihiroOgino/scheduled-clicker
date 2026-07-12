#include "post_router.h"

const post_handler_t ir_send_handler = [](const std::vector<uint8_t> &payload,
                                          std::string &response_body) {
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
