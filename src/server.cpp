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
	const auto before_init_time = time(NULL);

	setenv("TZ", "JST-9", 1);
	const auto num_sntp_servers = sizeof(sntp_servers) / sizeof(sntp_servers[0]);
	sntp_setoperatingmode(SNTP_OPMODE_POLL);
	for (int i = 0; i < num_sntp_servers; i++) {
		sntp_setservername(i, sntp_servers[i]);
	}
	sntp_init();

	const int max_retry_count = 5;
	const ulong decade_sec = 10 * 365 * 24 * 60 * 60;
	bool succeeded = false;
	for (int i = 0; i < max_retry_count; i++) {
		const auto now = time(NULL);
		const auto elapsed = difftime(now, before_init_time);
		if (elapsed > decade_sec) {
			printf("SNTP time synchronized: %s", ctime(&now));
			succeeded = true;
			break;
		}
		printf("Waiting for SNTP time synchronization(%d/%d)...\n", i + 1,
		       max_retry_count);
		sleep_ms(1000);
	}
	if (!succeeded) {
		printf("Failed to synchronize SNTP time. (It may still succeed later in "
		       "the background.)\n");
	}
}
