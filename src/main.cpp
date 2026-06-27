#include "hardware/clocks.h"
#include "hardware/uart.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"
#include "wifi_config.h"
#include <stdio.h>

#define GPIO_PWM_PIN 15
#define GPIO_SENSOR_PIN 16

void gpio_callback(uint gpio, uint32_t events) {
	if (gpio != GPIO_SENSOR_PIN) {
		return;
	}
	printf("Time: %d, Sensor IRQ: events=0x%x, state=%d\n", time_us_32(), events,
	       gpio_get(GPIO_SENSOR_PIN));
}

int main() {
	stdio_init_all();

	if (cyw43_arch_init()) {
		printf("Wi-Fi init failed\n");
		return -1;
	}

	// cyw43_arch_enable_sta_mode();
	// printf("Connecting to Wi-Fi...\n");
	// if (cyw43_arch_wifi_connect_timeout_ms(WIFI_SSID, WIFI_PASSWORD,
	//                                        CYW43_AUTH_WPA2_AES_PSK, 30000)) {
	// 	printf("failed to connect.\n");
	// 	return 1;
	// } else {
	// 	printf("Connected.\n");
	// 	uint8_t *ip_address = (uint8_t *)&(cyw43_state.netif[0].ip_addr.addr);
	// 	printf("IP address %d.%d.%d.%d\n", ip_address[0], ip_address[1],
	// 	       ip_address[2], ip_address[3]);
	// }

	gpio_init(GPIO_SENSOR_PIN);
	gpio_set_dir(GPIO_SENSOR_PIN, GPIO_IN);

	gpio_set_irq_enabled_with_callback(GPIO_SENSOR_PIN,
	                                   GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
	                                   true, &gpio_callback);

	gpio_init(GPIO_PWM_PIN);
	gpio_set_dir(GPIO_PWM_PIN, GPIO_OUT);

	bool pwm_state = false;

	while (true) {
		sleep_ms(1000);
		printf(".");
	}
}
