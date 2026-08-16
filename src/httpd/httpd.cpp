#include "httpd.h"

#include <cstring>
#include <lwip/apps/httpd.h>
#include <pico/cyw43_arch.h>
#include <stdio.h>
#include <time.h>

#define __INDEX_SHTML "/index.shtml"
#define __EMPTY_HTML "/empty.html"

const char *index_cgi_handler(int iIndex, int iNumParams, char *pcParam[],
                              char *pcValue[]) {
  return __INDEX_SHTML;
}

const tCGI cgi_handler[] = {
    {"/", index_cgi_handler},
    {"/aaa", index_cgi_handler},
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
  cyw43_arch_lwip_begin();
  http_set_cgi_handlers(cgi_handler, num_cgi_handlers);
  http_set_ssi_handler(ssi_handler, ppc_tags, num_ppc_tags);
  httpd_init();
  cyw43_arch_lwip_end();
}
