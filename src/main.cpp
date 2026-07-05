#include "lwipopts.h"

#include "hardware/watchdog.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include <cstring>
#include <stdio.h>

#include "alarm.h"
#include "app.h"
#include "env.h"
#include "flash.h"
#include "ir.h"
#include "server.h"

#define GPIO_PWM_PIN 15
#define GPIO_SENSOR_PIN 16

IR *ir_instance = nullptr;

int main() {
	stdio_init_all();

	if (watchdog_enable_caused_reboot()) {
		printf("Rebooted by Watchdog!\n");
	} else {
		printf("Clean boot\n");
	}

	init_alarm();
	init_watchdog();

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

	start_httpd_server();

	// init_sntp_client();
	// register_regular_task();

	ir_instance = new IR(GPIO_PWM_PIN);

	printf("Boot complete.\n");

	print_flash_info();

	while (true) {
		__nop();
	}
}
