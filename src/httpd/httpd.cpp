#include "httpd.h"

#include <cstring>
#include <lwip/apps/httpd.h>
#include <stdio.h>
#include <time.h>

#define __INDEX_SHTML "/index.shtml"
#define __EMPTY_HTML "/empty.html"

const char *index_cgi_handler(int iIndex, int iNumParams, char *pcParam[],
                              char *pcValue[]) {
  return __INDEX_SHTML;
}

const char *ir_send_cgi(int iIndex, int iNumParams, char *pcParam[],
                        char *pcValue[]) {
  return __EMPTY_HTML;
}

const char *ir_record_cgi(int iIndex, int iNumParams, char *pcParam[],
                          char *pcValue[]) {
  return __EMPTY_HTML;
}

const char *ir_delete_cgi(int iIndex, int iNumParams, char *pcParam[],
                          char *pcValue[]) {
  return __EMPTY_HTML;
}

const char *task_create_cgi(int iIndex, int iNumParams, char *pcParam[],
                            char *pcValue[]) {
  return __EMPTY_HTML;
}

const char *task_delete_cgi(int iIndex, int iNumParams, char *pcParam[],
                            char *pcValue[]) {
  return __EMPTY_HTML;
}

const tCGI cgi_handler[] = {
    {"/", index_cgi_handler},
    // {"/api/ir/send", ir_send_cgi},
    // {"/api/ir/record", ir_record_cgi},
    // {"/api/ir/delete", ir_delete_cgi},
    // {"/api/task/create", task_create_cgi},
    // {"/api/task/delete", task_delete_cgi},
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
