#include "server.h"

#include "lwip/apps/fs.h"
#include "lwip/apps/httpd.h"
#include "time.h"
#include <cstring>
#include <stdio.h>
#include <string>
#include <unordered_map>

enum post_handler_t {
	hoge = 0,
};

const std::unordered_map<std::string, post_handler_t> uri_to_post_handler_t = {
    {"/hoge", hoge},
};

std::unordered_map<void *, post_handler_t> post_handlers;

err_t httpd_post_begin(void *connection, const char *uri,
                       const char *http_request, u16_t http_request_len,
                       int content_len, char *response_uri,
                       u16_t response_uri_len, u8_t *post_auto_wnd) {
	const auto handler = uri_to_post_handler_t.find(uri);
	if (handler == uri_to_post_handler_t.end()) {
		snprintf(response_uri, response_uri_len, "/404.html");
		return ERR_VAL;
	}
	post_handlers[connection] = handler->second;
	return ERR_OK;
}

err_t httpd_post_receive_data(void *connection, struct pbuf *p) {
	const auto h = post_handlers.find(connection);
	if (h == post_handlers.end()) {
		return ERR_VAL;
	}

	switch (h->second) {
	case hoge:
		printf("Received data for /hoge: %.*s\n", p->len, (char *)p->payload);
		break;
	}
	return ERR_OK;
}

void httpd_post_finished(void *connection, char *response_uri,
                         u16_t response_uri_len) {
	const auto h = post_handlers.find(connection);
	if (h == post_handlers.end()) {
		snprintf(response_uri, response_uri_len, "/404.html");
		return;
	}

	switch (h->second) {
	case hoge:
		snprintf(response_uri, response_uri_len, "/hoge.html");
		break;
	}
	post_handlers.erase(connection);
}

const char *home_cgi_handler(int iIndex, int iNumParams, char *pcParam[],
                             char *pcValue[]) {
	printf("home_cgi_handler called with iIndex=%d, iNumParams=%d\n", iIndex,
	       iNumParams);
	return "/index.shtml";
}

const tCGI cgi_handler[] = {
    {"", home_cgi_handler},
};
const size_t num_cgi_handlers = sizeof(cgi_handler) / sizeof(cgi_handler[0]);

const char *ppc_tags[] = {"time"};
const size_t num_ppc_tags = sizeof(ppc_tags) / sizeof(ppc_tags[0]);

uint16_t ssi_handler(int iIndex, char *pcInsert, int iInsertLen) {
	switch (iIndex) {
	case 0: {
		const auto now_sec = time(nullptr);
		const auto now = localtime(&now_sec);
		return snprintf(pcInsert, iInsertLen, "%04d-%02d-%02d %02d:%02d:%02d",
		                now->tm_year + 1900, now->tm_mon + 1, now->tm_mday,
		                now->tm_hour, now->tm_min, now->tm_sec);
	}
	default:
		break;
	}
	return HTTPD_SSI_TAG_UNKNOWN;
}

void start_httpd_server() {
	for (size_t i = 0; i < num_ppc_tags; i++) {
		const size_t l = strlen(ppc_tags[i]);
		if (l > LWIP_HTTPD_MAX_TAG_NAME_LEN) {
			printf("Warning: SSI tag '%s' is too long for "
			       "LWIP_HTTPD_MAX_TAG_NAME_LEN(%d)\n",
			       ppc_tags[i], LWIP_HTTPD_MAX_TAG_NAME_LEN);
		}
	}
	http_set_cgi_handlers(cgi_handler, num_cgi_handlers);
	http_set_ssi_handler(ssi_handler, ppc_tags, num_ppc_tags);
	httpd_init();
}

int fs_open_custom(struct fs_file *file, const char *name) { return 0; }

void fs_close_custom(struct fs_file *file) { /* no op */ }
