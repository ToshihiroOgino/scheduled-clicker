#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include <cstring>
#include <stdio.h>

#include "alarm.h"
#include "env.h"
#include "ir.h"
#include "server.h"

#define GPIO_PWM_PIN 15
#define GPIO_SENSOR_PIN 16

void print_time(const time_t t) {
	struct tm *tm_info = localtime(&t);
	char buffer[26];
	strftime(buffer, 26, "%Y-%m-%d %H:%M:%S", tm_info);
	printf("Current time: %s\n", buffer);
}

int main() {
	stdio_init_all();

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

	init_sntp_client();
	start_httpd_server();

	init_alarm();

	auto ir = IR(GPIO_PWM_PIN);

	char cmd[64];

	printf("Boot complete.\n");

	while (true) {
		// printf(".");
		// sleep_ms(1000);
		printf("Waiting for command...\n");
		scanf("%63s", cmd);
		if (strcmp(cmd, "play") == 0) {
			printf("Playing back events...\n");
			ir.play();
			printf("Playback finished.\n");
		} else if (strcmp(cmd, "now") == 0) {
			const auto now = time(NULL);
			print_time(now);
		} else if (strcmp(cmd, "alarm") == 0) {
			try_alarm();
		} else {
			printf("Unknown command: %s\n", cmd);
		}
	}
}
