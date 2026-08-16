#include "post_router.h"

#include "util.h"
#include <cstdlib>
#include <format>
#include <lwip/apps/fs.h>
#include <lwip/apps/httpd.h>
#include <string>
#include <unordered_map>
#include <vector>

typedef struct __session {
  const std::string uri;
  const post_handler_t handler;
  std::vector<uint8_t> payload = {};
  std::string response_json;
  // Full HTTP response (headers + body). lwIP keeps the pointer we hand it in
  // fs_open_custom until the response has been sent, so the buffer has to
  // outlive that call; the session is destroyed in fs_close_custom instead.
  std::string http_response;
  bool finished;
} session_t;

std::unordered_map<void *, session_t> sessions;

bool is_post_endpoint_exists(const char *uri) {
  return post_handlers.find(uri) != post_handlers.end();
}

err_t httpd_post_begin(void *connection, const char *uri,
                       const char *http_request, u16_t http_request_len,
                       int content_len, char *response_uri,
                       u16_t response_uri_len, u8_t *post_auto_wnd) {
  safe_printf("httpd_post_begin");
  const auto handler = post_handlers.find(uri);
  if (handler == post_handlers.end()) {
    snprintf(response_uri, response_uri_len, NOT_FOUND_RESPONSE_URI);
    return ERR_ARG;
  }
  sessions.insert({
      connection,
      {
          .uri = std::string(uri),
          .handler = handler->second,
          .finished = false,
      },
  });
  return ERR_OK;
}

err_t httpd_post_receive_data(void *connection, struct pbuf *p) {
  if (p == nullptr) {
    return ERR_OK;
  }
  auto session_it = sessions.find(connection);
  if (session_it == sessions.end()) {
    pbuf_free(p);
    return ERR_ARG;
  }

  if (session_it->second.payload.size() + p->len <= MAX_POST_PAYLOAD_SIZE) {
    session_it->second.payload.insert(session_it->second.payload.end(),
                                      (uint8_t *)p->payload,
                                      (uint8_t *)p->payload + p->len);
  }
  pbuf_free(p);
  return ERR_OK;
}

void httpd_post_finished(void *connection, char *response_uri,
                         u16_t response_uri_len) {
  auto session_it = sessions.find(connection);
  if (session_it == sessions.end()) {
    snprintf(response_uri, response_uri_len, NOT_FOUND_RESPONSE_URI);
    return;
  }
  if (session_it->second.handler != nullptr) {
    // Handlers run inside an lwIP C callback, so no exception may escape here.
    try {
      session_it->second.handler(session_it->second.payload,
                                 session_it->second.response_json);
    } catch (const std::exception &e) {
      printf("Handler for %s threw: %s\n", session_it->second.uri.c_str(),
             e.what());
      session_it->second.response_json =
          R"({"status":"error","message":"internal error"})";
    }
  } else {
    printf("No handler found for URI: %s\n", session_it->second.uri.c_str());
  }
  // URI format: /endpoint/<connection_pointer>
  snprintf(response_uri, response_uri_len, "%s/%p",
           session_it->second.uri.c_str(), connection);
}

int fs_open_custom(struct fs_file *file, const char *name) {
  safe_printf("fs_open_custom");
  if (file == nullptr || name == nullptr) {
    // If the file or name is null, return 0 to indicate there is no custom file
    // to open.
    return 0;
  }

  // Parse the URI to get the connection pointer
  const auto idx = std::string(name).find_last_of('/');
  if (idx == std::string::npos) {
    return 0;
  }
  const auto prefix = std::string(name).substr(0, idx);
  if (!is_post_endpoint_exists(prefix.c_str())) {
    return 0;
  }
  const auto identifier = std::string(name).substr(idx + 1);
  void *connection =
      reinterpret_cast<void *>(strtoull(identifier.c_str(), nullptr, 16));
  const auto session_it = sessions.find(connection);
  if (session_it == sessions.end()) {
    return 0;
  }

  session_it->second.http_response =
      std::format("HTTP/1.0 200 OK\n"
                  "Content-Type: text/json\n"
                  "Content-Length: {}\n"
                  "\n"
                  "{}",
                  session_it->second.response_json.length(),
                  session_it->second.response_json.c_str());
  file->data = session_it->second.http_response.c_str();
  file->len = session_it->second.http_response.length();
  file->index = file->len;
  file->flags = FS_FILE_FLAGS_HEADER_INCLUDED | FS_FILE_FLAGS_CUSTOM;
  session_it->second.finished = true;
  return 1;
}

void fs_close_custom(struct fs_file *file) {
  safe_printf("fs_close_custom");
  if (file == nullptr || file->data == nullptr) {
    return;
  }
  for (auto it = sessions.begin(); it != sessions.end(); ++it) {
    if (it->second.finished) {
      sessions.erase(it);
      return;
    }
  }
}
