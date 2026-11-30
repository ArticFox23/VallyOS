#ifndef VALLY_NETWORK_H
#define VALLY_NETWORK_H
#include "boot_info.h"

typedef struct {
    vally_u32 address;
    vally_u32 netmask;
    vally_u32 gateway;
    vally_u32 dns;
} vally_ipv4_config;

int network_dhcp_configure(vally_u32 timeout_ms);
int network_get_ipv4_config(vally_ipv4_config *config);
int network_dns_resolve(const char *hostname, vally_u32 *address);
int network_ping(vally_u32 address, vally_u32 *elapsed_ms);
int network_tcp_connect(vally_u32 address, vally_u16 port, vally_u32 timeout_ms);
int network_tcp_send(const void *data, vally_u32 length);
int network_tcp_receive(void *buffer, vally_u32 capacity, vally_u32 *length, vally_u32 timeout_ms);
void network_tcp_close(void);
int network_udp_send(vally_u32 destination, vally_u16 source_port, vally_u16 destination_port, const void *payload, vally_u32 payload_length);
int network_udp_receive(vally_u16 port, vally_u32 *source, vally_u16 *source_port, void *payload, vally_u32 capacity, vally_u32 *length, vally_u32 timeout_ms);
#endif
