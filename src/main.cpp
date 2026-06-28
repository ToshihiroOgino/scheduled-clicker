#include "hardware/clocks.h"
#include "hardware/pwm.h"
#include "hardware/uart.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include <cstring>
#include <stdio.h>

#include "env.h"
#include "server.h"
#include "signal.h"

#define GPIO_PWM_PIN 15
#define GPIO_SENSOR_PIN 16
#define GPIO_IRQ_EVENT_MASK (GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL)

typedef struct {
	uint32_t timestamp;
	uint32_t event;
} gpio_event_log_entry_t;

#define EDGE_BUFFER_SIZE 256
size_t edge_buffer_index = 0;
size_t num_edge_events = 0;
gpio_event_log_entry_t edge_buffer[EDGE_BUFFER_SIZE];

size_t event_count = 0;
gpio_event_log_entry_t captured_events[EDGE_BUFFER_SIZE];

void gpio_callback(uint gpio, uint32_t events) {
	if (gpio != GPIO_SENSOR_PIN) {
		return;
	}
	const auto state = gpio_get(GPIO_SENSOR_PIN);
	const auto now = time_us_32();
	edge_buffer[edge_buffer_index].timestamp = now;
	edge_buffer[edge_buffer_index].event = events;
	edge_buffer_index = (edge_buffer_index + 1) & (EDGE_BUFFER_SIZE - 1);
	num_edge_events++;
}

void scan_start_ir_signal() {
	edge_buffer_index = 0;
	num_edge_events = 0;
	printf("Scanning IR signal...\n");
	gpio_set_irq_enabled(GPIO_SENSOR_PIN, GPIO_IRQ_EVENT_MASK, true);
}

void scan_stop_ir_signal() {
	gpio_set_irq_enabled(GPIO_SENSOR_PIN, GPIO_IRQ_EVENT_MASK, false);
	printf("IR signal scan stopped.\n");
	if (edge_buffer_index == 0) {
		printf("No events captured.\n");
		return;
	}

	const auto begin = edge_buffer[0].timestamp;
	printf("Captured %d events:\n", edge_buffer_index);
	for (int i = 0; i < edge_buffer_index; i++) {
		edge_buffer[i].timestamp -= begin;
		printf("Event %d: duration=%u, event=%x\n", i, edge_buffer[i].timestamp,
		       edge_buffer[i].event);
	}
	if (num_edge_events > EDGE_BUFFER_SIZE) {
		printf("Warning: Edge buffer overflow, some events have been lost.\n");
	}
	memcpy(captured_events, edge_buffer,
	       sizeof(gpio_event_log_entry_t) * edge_buffer_index);
	event_count = edge_buffer_index;
	edge_buffer_index = 0;
	num_edge_events = 0;
}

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

	gpio_init(GPIO_SENSOR_PIN);
	gpio_set_dir(GPIO_SENSOR_PIN, GPIO_IN);

	gpio_set_irq_enabled_with_callback(GPIO_SENSOR_PIN, GPIO_IRQ_EVENT_MASK,
	                                   false, &gpio_callback);

	char cmd[64];

	printf("Boot complete.\n");

	while (true) {
		// printf(".");
		// sleep_ms(1000);
		printf("Waiting for command...\n");
		scanf("%63s", cmd);
		if (strcmp(cmd, "scan") == 0) {
			scan_start_ir_signal();
		} else if (strcmp(cmd, "stop") == 0) {
			scan_stop_ir_signal();
		} else if (strcmp(cmd, "play") == 0) {
			printf("Playing back events...\n");
			play_signal();
			printf("Playback finished.\n");
		} else if (strcmp(cmd, "now") == 0) {
			const auto now = time(NULL);
			print_time(now);
		}
	}
}
