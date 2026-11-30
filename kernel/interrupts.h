#ifndef VALLY_INTERRUPTS_H
#define VALLY_INTERRUPTS_H

#include "boot_info.h"

#define VALLY_TIMER_HZ 100
#define VALLY_CRASH_CONTEXT_KERNEL 0
#define VALLY_CRASH_CONTEXT_MEMORY 1
#define VALLY_CRASH_CONTEXT_STORAGE 2
#define VALLY_CRASH_CONTEXT_NETWORK 3
#define VALLY_CRASH_CONTEXT_UI 4

void interrupts_init(const vally_boot_info *boot_info);
vally_u64 timer_ticks(void);
vally_u64 timer_milliseconds(void);
vally_u32 timer_frequency(void);
void timer_set_frequency(vally_u32 hz);
vally_u64 timer_idle_ticks(void);
void interrupts_set_idle(vally_u32 idle);
void interrupts_set_crash_context(vally_u32 context);

#endif
