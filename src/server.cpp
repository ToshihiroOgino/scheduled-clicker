#include "server.h"

#include "env.h"

#include "lwip/apps/fs.h"
#include "lwip/apps/httpd.h"
#include "lwip/apps/mdns.h"
#include "lwip/apps/sntp.h"
#include "pico/cyw43_arch.h"

#define SNTP_SERVER_0 "time.cloudflare.com"
#define SNTP_SERVER_1 "time.google.com"
#define SNTP_SERVER_2 "ntp.nict.jp"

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

void init_sntp_client() {
	sntp_setoperatingmode(SNTP_OPMODE_POLL);
	sntp_setservername(0, SNTP_SERVER_0);
	sntp_setservername(1, SNTP_SERVER_1);
	sntp_setservername(2, SNTP_SERVER_2);
	setenv("TZ", "JST-9", 1);
	sntp_init();

	const int max_retries = 15;
	for (int i = 0; i < max_retries && (sntp_getreachability(0) == 0); i++) {
		printf("Waiting for SNTP server to become reachable(%d/%d)...\n", i + 1,
		       max_retries);
		sleep_ms(1000);
	}

	auto addr = sntp_getserver(0);
	printf("NTP server address resolved: %s=%s\n", SNTP_SERVER_0,
	       ipaddr_ntoa(addr));

	ulong begin_at = time_us_64();
	while (sntp_getreachability(0) == 0) {
		if (time_us_64() - begin_at > 10 * 1000 * 1000) {
			printf("Failed to reach SNTP server.\n");
			break;
		}
		sleep_ms(100);
	}
}
