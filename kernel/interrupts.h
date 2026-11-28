#ifndef VALLY_INTERRUPTS_H
#define VALLY_INTERRUPTS_H

#include "boot_info.h"

#define VALLY_TIMER_HZ 100

void interrupts_init(const vally_boot_info *boot_info);
vally_u64 timer_ticks(void);

#endif
