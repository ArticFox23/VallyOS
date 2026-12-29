#ifndef VALLY_PROCESS_H
#define VALLY_PROCESS_H
#include "boot_info.h"
#define VALLY_PROCESS_COUNT 2
enum vally_process_state { PROCESS_EMPTY, PROCESS_READY, PROCESS_SLEEPING, PROCESS_EXITED, PROCESS_FAULTED };
typedef struct {
    vally_u32 id,state,exception;
    vally_u64 ticks,messages;
} vally_process_info;
int process_init(void);
int process_available(void);
int process_start_demo(void);
void process_stop_all(void);
void process_step(void);
void process_info(vally_u32 index,vally_process_info *out);
#endif
