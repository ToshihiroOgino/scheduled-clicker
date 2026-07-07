#ifndef LWIPOPTS_H
#define LWIPOPTS_H

/* lwIP options for the native Windows host build (win32 pcapif port).
 * Kept separate from ../../opts/lwipopts.h, which targets the Pico / cyw43. */

#include <stdlib.h> /* rand() for LWIP_RAND() */

/* --- core model: no OS, single main loop calling sys_check_timeouts() --- */
#define NO_SYS 1
#define SYS_LIGHTWEIGHT_PROT 1 /* pcapif uses a background RX thread */
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0
#define LWIP_NETIF_API 0

/* --- memory (host has plenty) --- */
#define MEM_LIBC_MALLOC 1
#define MEMP_MEM_MALLOC 1
#define MEM_ALIGNMENT 4
#define MEM_SIZE (64 * 1024)
#define PBUF_POOL_SIZE 32
#define MEMP_NUM_TCP_SEG 32
#define MEMP_NUM_TCP_PCB 12

/* --- protocols --- */
#define LWIP_ARP 1
#define LWIP_ETHERNET 1
#define LWIP_IPV4 1
#define LWIP_IPV6 0
#define LWIP_ICMP 1
#define LWIP_RAW 1
#define LWIP_UDP 1
#define LWIP_TCP 1
#define LWIP_DHCP 0 /* static IP on the host-only segment (no DHCP server) */
#define LWIP_DNS 0

#define TCP_MSS 1460
#define TCP_WND (8 * TCP_MSS)
#define TCP_SND_BUF (8 * TCP_MSS)
#define TCP_SND_QUEUELEN ((4 * (TCP_SND_BUF) + (TCP_MSS - 1)) / (TCP_MSS))

/* --- netif callbacks (main.c prints the DHCP-assigned address) --- */
#define LWIP_NETIF_STATUS_CALLBACK 1
#define LWIP_NETIF_LINK_CALLBACK 1
#define LWIP_NETIF_HOSTNAME 1

/* pcapif has no checksum offload: let lwIP compute all checksums. */
#define LWIP_CHKSUM_ALGORITHM 3

#define LWIP_RAND() ((u32_t)rand())

/* --- httpd app (mirrors the CGI/SSI features used by src/httpd.cpp) --- */
#define LWIP_HTTPD 1
#define LWIP_HTTPD_CGI 1
#define LWIP_HTTPD_SSI 1
#define LWIP_HTTPD_SSI_INCLUDE_TAG 0
#define LWIP_HTTPD_DYNAMIC_HEADERS 1
#define HTTPD_FSDATA_FILE "fsdata_content.c"

#endif /* LWIPOPTS_H */
