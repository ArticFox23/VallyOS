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
#endif
