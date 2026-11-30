#ifndef VALLY_PCNET_H
#define VALLY_PCNET_H
#include "boot_info.h"

/* Detection and I/O reset only; no packet or IP stack is available yet. */
int pcnet_probe_reset(void);
vally_u16 pcnet_io_base(void);

#endif
