#ifndef VALLY_XHCI_H
#define VALLY_XHCI_H
#include "boot_info.h"
typedef struct {vally_u32 controllers,mapped,ports,connected,slots;} vally_xhci_info;
/* Read-only PCI/MMIO capability probe. Does not take ownership of firmware. */
void xhci_probe(vally_xhci_info *info);
#endif
