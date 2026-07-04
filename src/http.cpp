#include "server.h"

#include "lwip/apps/httpd.h"

const tCGI cgi_handler[] = {{
    "/",
}};
const size_t num_cgi_handlers = sizeof(cgi_handler) / sizeof(cgi_handler[0]);

const char *index_cgi_handler(int iIndex, int iNumParams, char *pcParam[],
                              char *pcValue[]) {
	return "/index.shtml";
}

const char *ppc_tags[] = {
    "timestamp",
};
const size_t num_ppc_tags = sizeof(ppc_tags) / sizeof(ppc_tags[0]);

uint16_t ssi_handler(int iIndex, char *pcInsert, int iInsertLen) {
	return snprintf(pcInsert, iInsertLen, "2024-06-05 12:00:00");
	switch (iIndex) {
	case 0:
		return snprintf(pcInsert, iInsertLen, "2024-06-05 12:00:00");
	default:
		return HTTPD_SSI_TAG_UNKNOWN;
	}
}

void start_httpd_server() {
	http_set_cgi_handlers(cgi_handler, num_cgi_handlers);
	http_set_ssi_handler(ssi_handler, ppc_tags, num_ppc_tags);
	httpd_init();
}
