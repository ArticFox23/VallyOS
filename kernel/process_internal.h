#ifndef VALLY_PROCESS_INTERNAL_H
#define VALLY_PROCESS_INTERNAL_H
#include "process.h"
typedef struct {
    vally_u64 r15,r14,r13,r12,r11,r10,r9,r8,rdi,rsi,rbp,rdx,rcx,rbx,rax;
    vally_u64 vector,error,rip,cs,rflags,rsp,ss;
} process_frame;
process_frame *process_dispatch(process_frame *frame);
void process_kernel_exception(vally_u64 vector,vally_u64 error,const void *frame);
void interrupts_process_gate(vally_u32 vector,void (*entry)(void),int user);
void interrupts_timer_tick(void);
#endif
