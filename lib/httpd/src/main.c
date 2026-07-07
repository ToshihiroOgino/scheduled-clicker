/* Native Windows host entry point for the lwIP httpd server.
 *
 * NO_SYS single-loop model: receive packets from the pcapif (WinPcap/Npcap)
 * driver, pump lwIP timers, and let the shared handlers in ../../src/httpd.cpp
 * serve the pages under ../../content.
 *
 * The server binds to a host-only "Microsoft KM-TEST Loopback Adapter"
 * (PACKET_LIB_ADAPTER_NR in lwipcfg.h) with a static IP, so it is reachable
 * only from this PC and never touches the physical LAN. */

#include <pcap.h> /* adapter listing only */
#include <stdio.h>
#include <windows.h>

#include "lwip/init.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "lwip/timeouts.h"

#include "pcapif.h"

#include "httpd.h"   /* start_httpd_server() - shared with the Pico build */
#include "lwipcfg.h" /* HTTPD_HOST_IP / _NETMASK / _GW */

static struct netif s_netif;

static void list_adapters(void) {
	pcap_if_t *alldevs, *d;
	char errbuf[PCAP_ERRBUF_SIZE];
	int i = 0;

	if (pcap_findalldevs(&alldevs, errbuf) == -1) {
		printf("pcap_findalldevs failed: %s\n", errbuf);
		printf("Is Npcap/WinPcap installed? Run as Administrator.\n");
		return;
	}
	printf("Network adapters (set index in lwipcfg.h PACKET_LIB_ADAPTER_NR):\n");
	for (d = alldevs; d != NULL; d = d->next, i++) {
		printf("  [%d] %s\n", i, d->description ? d->description : d->name);
	}
	pcap_freealldevs(alldevs);
}

static void netif_status_cb(struct netif *nif) {
	if (netif_is_up(nif) && !ip4_addr_isany(netif_ip4_addr(nif))) {
		printf("netif up: http://%s/\n", ip4addr_ntoa(netif_ip4_addr(nif)));
	}
}

int main(void) {
	ip4_addr_t ipaddr, netmask, gw;

	setvbuf(stdout, NULL, _IONBF, 0); /* immediate logs for dev use */

	list_adapters();

	ip4addr_aton(HTTPD_HOST_IP, &ipaddr);
	ip4addr_aton(HTTPD_HOST_NETMASK, &netmask);
	ip4addr_aton(HTTPD_HOST_GW, &gw);

	lwip_init();

	/* pcapif_init reads PACKET_LIB_ADAPTER_NR from lwipcfg.h; netif_input is
	 * the correct input path for NO_SYS. */
	netif_add(&s_netif, &ipaddr, &netmask, &gw, NULL, pcapif_init, netif_input);
	netif_set_default(&s_netif);
	netif_set_status_callback(&s_netif, netif_status_cb);
	netif_set_up(&s_netif);

	start_httpd_server();
	printf("httpd started at http://%s/ (this PC only)\n", HTTPD_HOST_IP);

	for (;;) {
		pcapif_poll(&s_netif);
		sys_check_timeouts();
		Sleep(1);
	}
	return 0;
}
