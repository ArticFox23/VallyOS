#ifndef VALLY_INTERRUPTS_H
#define VALLY_INTERRUPTS_H

#include "boot_info.h"

#define VALLY_TIMER_HZ 100

void interrupts_init(const vally_boot_info *boot_info);
vally_u64 timer_ticks(void);
vally_u64 timer_milliseconds(void);
vally_u32 timer_frequency(void);
void timer_set_frequency(vally_u32 hz);
vally_u64 timer_idle_ticks(void);
void interrupts_set_idle(vally_u32 idle);

#endif
