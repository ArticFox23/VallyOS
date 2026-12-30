#ifndef VALLY_VEMS_H
#define VALLY_VEMS_H
#include "boot_info.h"
/* Profiles 0, 1, 2 are performance, balanced and energy saving. */
vally_u32 vems_timer_rate(vally_u32 profile,vally_u64 idle_ms,int busy);
#endif
