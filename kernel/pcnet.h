#ifndef VALLY_PCNET_H
#define VALLY_PCNET_H
#include "boot_info.h"

/* Polled PCnet-PCI DMA driver. Ethernet frames only; no IP stack yet. */
int pcnet_init(void);
int pcnet_send(const void *frame,vally_u32 length);
int pcnet_receive(void *frame,vally_u32 capacity,vally_u32 *length);
const vally_u8 *pcnet_mac_address(void);
vally_u32 pcnet_transmit_busy_count(void);
vally_u32 pcnet_transmit_error_count(void);
#endif
