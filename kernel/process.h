#ifndef VALLY_PROCESS_H
#define VALLY_PROCESS_H
#include "boot_info.h"
#define VALLY_PROCESS_COUNT 4
#define VALLY_PROCESS_CAP_IPC 1U
enum vally_process_state { PROCESS_EMPTY, PROCESS_READY, PROCESS_SLEEPING, PROCESS_EXITED, PROCESS_FAULTED, PROCESS_WAITING };
typedef struct {
    vally_u32 id,state,exception;
    vally_u64 ticks,messages;
} vally_process_info;
int process_init(void);
int process_available(void);
/* VEX1 contains six little-endian u32 values followed by code and data. */
typedef struct { vally_u32 magic,version,code_size,data_size,entry,capabilities; } vally_executable_header;
#define VALLY_EXEC_MAGIC 0x31584556U
int process_launch_image(const void *image,vally_u32 size,vally_u32 granted);
/* Kernel-only policy. A grant permits sending to this live process slot. */
int process_grant_peer(vally_u32 sender,vally_u32 receiver);
int process_bind_service(vally_u32 service,vally_u32 owner);
int process_editor_start(const char *text,vally_u32 length);
/* Kernel-owned arithmetic service, executed in a private ring-3 address space. */
int process_calculate(vally_u32 operation,vally_u64 left,vally_u64 right,vally_u64 *result);
int process_editor_event(vally_u32 id,vally_u32 action,char ch,char *text,vally_u32 capacity,vally_u32 *length,vally_u32 *cursor);
void process_close(vally_u32 id);
int process_start_demo(void);
int process_terminate(vally_u32 id);
void process_stop_all(void);
void process_step(void);
void process_info(vally_u32 index,vally_process_info *out);
#endif
