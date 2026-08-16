#include "alarm.h"
#include "app.h"
#include "env.h"
#include "httpd/httpd.h"
#include "ir.h"
#include "server.h"
#include "task.h"
#include "util.h"
#include <cstring>
#include <hardware/sync.h>
#include <hardware/watchdog.h>
#include <pico/cyw43_arch.h>
#include <pico/stdlib.h>
#include <stdio.h>

int main() {
  stdio_init_all();

  init_safe_printf(true);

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

  auto ir = IR::get_instance();
  auto task_manager = TaskManager::get_instance();
  task_manager->start_auto_tick();

  printf("Boot complete.\n");

  while (true) {
    // IR operations are queued from IRQ contexts (lwIP callbacks, task ticks)
    // and executed here, where blocking for seconds is harmless.
    app_poll();
    __wfe();
  }
}
