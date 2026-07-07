#ifndef LWIPCFG_H
#define LWIPCFG_H

/* Host-port configuration consumed by the win32 pcapif driver.
 *
 * PACKET_LIB_ADAPTER_NR selects which network adapter lwIP binds to.
 * Run  build/httpd_host  once: on start it lists every adapter with its index.
 *
 * We bind to a "Microsoft KM-TEST Loopback Adapter" so the server lives on a
 * host-only virtual segment: it is reachable ONLY from this PC, never from the
 * physical LAN. No DHCP server exists there, so both sides use static IPs
 * (see HTTPD_HOST_* below and the Windows-side address in README.md). */
#define PACKET_LIB_ADAPTER_NR 7

/* Alternatively pin the adapter by GUID (comment out ADAPTER_NR above):
 * #define PACKET_LIB_ADAPTER_GUID "{00000000-0000-0000-0000-000000000000}" */

/* MAC address the virtual (pcapif) netif presents on the segment. */
#define LWIP_MAC_ADDR_BASE { 0x00, 0x23, 0xc1, 0xde, 0xd0, 0x0d }

/* Static addressing on the host-only loopback segment.
 *   HTTPD_HOST_GW must match the IP you assign to the Windows loopback adapter.
 *   Browse to http://<HTTPD_HOST_IP>/ from this PC. */
#define HTTPD_HOST_IP      "192.168.7.2"
#define HTTPD_HOST_NETMASK "255.255.255.0"
#define HTTPD_HOST_GW      "192.168.7.1"

#endif /* LWIPCFG_H */
