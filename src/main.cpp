#define DEBUG_ENABLED 1

#include "app.h"
#include "env.h"
#include "flash.h"
#include "httpd/httpd.h"
#include "ir.h"
#include "server.h"
#include "task.h"
#include "util.h"
#include <cstring>
#include <hardware/sync.h>
#include <hardware/watchdog.h>
#include <pico/cyw43_arch.h>
#include <stdio.h>

int main() {
	stdio_init_all();

	// Initialize the critical section used by safe_printf() before anything can
	// call it (alarm callbacks run in interrupt context).
	init_safe_printf();

	if (watchdog_enable_caused_reboot()) {
		printf("Rebooted by Watchdog!\n");
	} else {
		printf("Clean boot\n");
	}

	init_watchdog();

	/*
	if (cyw43_arch_init()) {
	  printf("Wi-Fi init failed\n");
	  return -1;
	}
	cyw43_arch_enable_sta_mode();
	printf("Connecting to Wi-Fi...\n");
	if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD,
	                                       CYW43_AUTH_WPA2_AES_PSK, 30000)) {
	  printf("failed to connect.\n");
	  return 1;
	} else {
	  printf("Connected.\n");
	  uint8_t *ip_address = (uint8_t *)&(cyw43_state.netif[0].ip_addr.addr);
	  printf("IP address %d.%d.%d.%d\n", ip_address[0], ip_address[1],
	         ip_address[2], ip_address[3]);
	}

	if (init_mdns_service()) {
	  printf("Failed to initialize mDNS service.\n");
	}

	start_httpd_server();*/

	// init_sntp_client();
	// register_regular_task();

	auto ir = IR::get_instance();
	auto task_manager = TaskManager::get_instance();

	printf("Boot complete.\n");

	const size_t buf_size = 256;
	char buf[buf_size];
	std::string name = "aaa";
	while (true) {
		__wfe();
		// printf("Enter command (record/play/delete/aaa): ");
		// printf("> ");
		// scanf("%s", buf);
		// if (strcmp(buf, "record") == 0) {
		// 	const auto res = ir->record_signal(name);
		// 	printf("Record result: %d\n", static_cast<int>(res));
		// } else if (strcmp(buf, "play") == 0) {
		// 	const auto res = ir->play_signal(name);
		// 	printf("Play result: %d\n", static_cast<int>(res));
		// } else if (strcmp(buf, "delete") == 0) {
		// 	const auto res = ir->delete_signal(name);
		// 	printf("Delete result: %d\n", static_cast<int>(res));
		// } else if (strcmp(buf, "a") == 0) {
		// 	const auto res = ir->play();
		// 	printf("Play result: %d\n", res);
		// } else {
		// 	printf("Unknown command: %s\n", buf);
		// }
	}
}
