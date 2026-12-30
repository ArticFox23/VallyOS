#ifndef VALLY_HDA_H
#define VALLY_HDA_H
#include "boot_info.h"
int hda_init(vally_u64 mmio);
int hda_start(int input,vally_u64 descriptor_page,vally_u64 buffer,vally_u32 bytes);
int hda_poll(void);
vally_u32 hda_position(void);
void hda_stop(void);
#endif
