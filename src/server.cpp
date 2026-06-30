#include "server.h"

#include "env.h"

#include "lwip/apps/fs.h"
#include "lwip/apps/httpd.h"
#include "lwip/apps/mdns.h"
#include "lwip/apps/sntp.h"
#include "pico/cyw43_arch.h"

const tCGI cgiHandler[] = {{
    "/",
}};
const size_t numCgiHandlers = sizeof(cgiHandler) / sizeof(cgiHandler[0]);

const char *index_cgi_handler(int iIndex, int iNumParams, char *pcParam[],
                              char *pcValue[]) {
	return "/index.html";
}

void start_httpd_server() {
	http_set_cgi_handlers(cgiHandler, numCgiHandlers);
	httpd_init();
}

int init_mdns_service() {
#if LWIP_MDNS_RESPONDER
	cyw43_arch_lwip_begin();
	mdns_resp_init();
	mdns_resp_add_netif(&cyw43_state.netif[CYW43_ITF_STA], MDNS_HOSTNAME);
	mdns_resp_add_service(&cyw43_state.netif[CYW43_ITF_STA], MDNS_HOSTNAME,
	                      "_http", DNSSD_PROTO_TCP, 80, nullptr, 0);
	cyw43_arch_lwip_end();
	return 0;
#else
	return -1;
#endif
}

const char *sntp_servers[] = {"time.cloudflare.com", "0.jp.pool.ntp.org",
                              "ntp.nict.jp"};

void init_sntp_client() {
	setenv("TZ", "JST-9", 1);
	const auto num_sntp_servers = sizeof(sntp_servers) / sizeof(sntp_servers[0]);
	sntp_setoperatingmode(SNTP_OPMODE_POLL);
	for (int i = 0; i < num_sntp_servers; i++) {
		sntp_setservername(i, sntp_servers[i]);
	}
	sntp_init();
}
