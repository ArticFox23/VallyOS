#include "process_internal.h"
#include "memory.h"
#include "interrupts.h"

#define PAGE 4096ULL
#define USER_BASE 0x400000000000ULL
#define ADDRESS_MASK 0x000ffffffffff000ULL
#define PRESENT 1ULL
#define WRITE 2ULL
#define USER 4ULL
#define NX (1ULL<<63)
#define TABLE_PAGES 10
#define STACK_BYTES 32768

typedef struct __attribute__((packed)) { vally_u16 limit; vally_u64 base; } descriptor_pointer;
typedef struct __attribute__((packed)) {
    vally_u32 reserved0;
    vally_u64 rsp[3],reserved1,ist[7],reserved2;
    vally_u16 reserved3,iomap;
} task_state_segment;
typedef char check_tss_size[sizeof(task_state_segment)==104?1:-1];

typedef struct {
    vally_u64 pages,cr3,wake,mail;
    vally_u32 state,exception,mail_full;
    process_frame *frame;
    unsigned char fx[512] __attribute__((aligned(16)));
    unsigned char stack[STACK_BYTES] __attribute__((aligned(16)));
} process;

static process tasks[VALLY_PROCESS_COUNT];
static vally_u64 gdt[1024] __attribute__((aligned(16)));
static task_state_segment tss __attribute__((aligned(16)));
static unsigned char initial_fx[512] __attribute__((aligned(16)));
unsigned char process_kernel_fx[512] __attribute__((aligned(16)));
vally_u64 process_kernel_rsp,process_kernel_cr3;
static vally_u64 kernel_cr3;
static vally_u16 user_cs,user_ss;
static int available,current=-1;
static vally_u32 next_task;
extern void process_enter(process_frame *,vally_u64,const void *);
extern void process_syscall_entry(void),process_timer_entry(void);
extern const unsigned char process_user_start[],process_user_end[];
extern void process_exception_0(void);
extern void process_exception_1(void);
extern void process_exception_2(void);
extern void process_exception_3(void);
extern void process_exception_4(void);
extern void process_exception_5(void);
extern void process_exception_6(void);
extern void process_exception_7(void);
extern void process_exception_8(void);
extern void process_exception_9(void);
extern void process_exception_10(void);
extern void process_exception_11(void);
extern void process_exception_12(void);
extern void process_exception_13(void);
extern void process_exception_14(void);
extern void process_exception_15(void);
extern void process_exception_16(void);
extern void process_exception_17(void);
extern void process_exception_18(void);
extern void process_exception_19(void);
extern void process_exception_20(void);
extern void process_exception_21(void);
extern void process_exception_22(void);
extern void process_exception_23(void);
extern void process_exception_24(void);
extern void process_exception_25(void);
extern void process_exception_26(void);
extern void process_exception_27(void);
extern void process_exception_28(void);
extern void process_exception_29(void);
extern void process_exception_30(void);
extern void process_exception_31(void);
static void (*const exception_entries[32])(void)={
    process_exception_0,process_exception_1,process_exception_2,process_exception_3,process_exception_4,process_exception_5,process_exception_6,process_exception_7,process_exception_8,process_exception_9,process_exception_10,process_exception_11,process_exception_12,process_exception_13,process_exception_14,process_exception_15,process_exception_16,process_exception_17,process_exception_18,process_exception_19,process_exception_20,process_exception_21,process_exception_22,process_exception_23,process_exception_24,process_exception_25,process_exception_26,process_exception_27,process_exception_28,process_exception_29,process_exception_30,process_exception_31
};

static vally_u64 read_cr3(void){vally_u64 v;__asm__ volatile("mov %%cr3,%0":"=r"(v));return v;}
static void cpuid(vally_u32 leaf,vally_u32 *a,vally_u32 *b,vally_u32 *c,vally_u32 *d){
    __asm__ volatile("cpuid":"=a"(*a),"=b"(*b),"=c"(*c),"=d"(*d):"a"(leaf),"c"(0));
}
static void enable_nx(void){
    vally_u32 lo,hi;
    __asm__ volatile("rdmsr":"=a"(lo),"=d"(hi):"c"(0xc0000080U));
    lo|=1U<<11;
    __asm__ volatile("wrmsr"::"a"(lo),"d"(hi),"c"(0xc0000080U):"memory");
}
static void zero(void *p,vally_u64 n){
    volatile unsigned char *b=p;while(n--)*b++=0;
}
static void debug(const char *s){
    while(*s){unsigned char c=(unsigned char)*s++;__asm__ volatile("outb %0,%1"::"a"(c),"Nd"((vally_u16)0xe9));}
}

int process_init(void){
    vally_u32 a,b,c,d;vally_u64 cr0,cr4,flags;
    descriptor_pointer old,installed;
    if(available)return 1;
    cpuid(0x80000000U,&a,&b,&c,&d);if(a<0x80000001U)return 0;
    cpuid(0x80000001U,&a,&b,&c,&d);if(!(d&(1U<<20)))return 0;
    __asm__ volatile("mov %%cr4,%0":"=r"(cr4));
    if(cr4&(1ULL<<12))return 0; /* Four-level paging only. */
    __asm__ volatile("sgdt %0":"=m"(old));
    vally_u32 slots=((vally_u32)old.limit+1+7)/8;
    if(!old.base||slots+4>1024)return 0;
    kernel_cr3=read_cr3();
    vally_u64 *root=(vally_u64 *)(kernel_cr3&ADDRESS_MASK);
    if(root[128]&PRESENT)return 0;
    __asm__ volatile("pushfq; popq %0; cli":"=r"(flags)::"memory");
    for(vally_u32 i=0;i<((vally_u32)old.limit+1);++i)
        ((unsigned char *)gdt)[i]=((const unsigned char *)old.base)[i];
    gdt[slots]=0x00cff2000000ffffULL;
    gdt[slots+1]=0x00affa000000ffffULL;
    user_ss=(vally_u16)(slots*8+3);user_cs=(vally_u16)((slots+1)*8+3);
    zero(&tss,sizeof(tss));tss.iomap=sizeof(tss);
    vally_u64 base=(vally_u64)&tss,limit=sizeof(tss)-1;
    gdt[slots+2]=(limit&0xffff)|((base&0xffffff)<<16)|(0x89ULL<<40)|
                 (((limit>>16)&15)<<48)|(((base>>24)&255)<<56);
    gdt[slots+3]=base>>32;
    installed.limit=(vally_u16)((slots+4)*8-1);installed.base=(vally_u64)gdt;
    enable_nx();
    /* Flush global translations and disable extended user state not saved by FXSAVE. */
    cr4=(cr4&~((1ULL<<7)|(1ULL<<16)|(1ULL<<18)))|(1ULL<<9)|(1ULL<<10);
    __asm__ volatile("mov %0,%%cr4"::"r"(cr4):"memory");
    __asm__ volatile("mov %%cr0,%0":"=r"(cr0));
    cr0=(cr0&~(1ULL<<2))|(1ULL<<1);
    __asm__ volatile("mov %0,%%cr0"::"r"(cr0):"memory");
    __asm__ volatile("fxsave64 %0":"=m"(process_kernel_fx));
    vally_u32 mxcsr=0x1f80;
    __asm__ volatile("fninit; ldmxcsr %0; fxsave64 %1; fxrstor64 %2"
        ::"m"(mxcsr),"m"(initial_fx),"m"(process_kernel_fx):"memory");
    __asm__ volatile("lgdt %0"::"m"(installed):"memory");
    vally_u16 tr=(vally_u16)((slots+2)*8);
    __asm__ volatile("ltr %w0"::"r"(tr):"memory");
    for(vally_u32 i=0;i<32;++i)interrupts_process_gate(i,exception_entries[i],0);
    interrupts_process_gate(32,process_timer_entry,0);
    interrupts_process_gate(128,process_syscall_entry,1);
    available=1;
    __asm__ volatile("pushq %0; popfq"::"r"(flags):"memory","cc");
    return 1;
}
int process_available(void){return available;}

static void release_tasks(void){
    for(vally_u32 i=0;i<VALLY_PROCESS_COUNT;++i){
        if(tasks[i].pages)memory_free_pages(tasks[i].pages,TABLE_PAGES);
        zero(&tasks[i],sizeof(tasks[i]));
    }
}
static int create_task(process *p,vally_u32 id){
    vally_u64 address=memory_alloc_pages(TABLE_PAGES);
    if(!address)return 0;
    p->pages=address;
    vally_u64 *pml4=(vally_u64 *)address,*pdpt=(vally_u64 *)(address+PAGE);
    vally_u64 *pd=(vally_u64 *)(address+2*PAGE),*pt=(vally_u64 *)(address+3*PAGE);
    vally_u64 *root=(vally_u64 *)(kernel_cr3&ADDRESS_MASK);
    zero((void *)address,TABLE_PAGES*PAGE);
    /* Restrict every inherited mapping at the top level, even if firmware marked it user-accessible. */
    for(vally_u32 i=0;i<512;++i)pml4[i]=root[i]&~USER;
    pml4[128]=(address+PAGE)|PRESENT|WRITE|USER;
    pdpt[0]=(address+2*PAGE)|PRESENT|WRITE|USER;
    pd[0]=(address+3*PAGE)|PRESENT|WRITE|USER;
    pt[0]=(address+4*PAGE)|PRESENT|USER;
    pt[1]=(address+5*PAGE)|PRESENT|WRITE|USER|NX;
    for(vally_u32 i=3;i<7;++i)pt[i]=(address+(i+3)*PAGE)|PRESENT|WRITE|USER|NX;
    vally_u64 length=(vally_u64)(process_user_end-process_user_start);
    if(length>PAGE)return 0;
    unsigned char *code=(unsigned char *)(address+4*PAGE);
    for(vally_u64 i=0;i<length;++i)code[i]=process_user_start[i];
    *(vally_u64 *)(address+5*PAGE)=id;
    for(vally_u32 i=0;i<512;++i)p->fx[i]=initial_fx[i];
    vally_u64 top=(vally_u64)(p->stack+sizeof(p->stack));
    p->frame=(process_frame *)(top-sizeof(process_frame));
    zero(p->frame,sizeof(*p->frame));
    p->frame->rip=USER_BASE;p->frame->cs=user_cs;p->frame->ss=user_ss;
    p->frame->rsp=USER_BASE+7*PAGE-16;p->frame->rflags=0x202;
    p->cr3=address;p->state=PROCESS_READY;
    return 1;
}
int process_start_demo(void){
    if(!available||current>=0)return 0;
    release_tasks();next_task=0;
    for(vally_u32 i=0;i<VALLY_PROCESS_COUNT;++i)
        if(!create_task(&tasks[i],i+1)){release_tasks();return 0;}
    return 1;
}
void process_stop_all(void){
    if(current>=0)return;
    for(vally_u32 i=0;i<VALLY_PROCESS_COUNT;++i)
        if(tasks[i].state==PROCESS_READY||tasks[i].state==PROCESS_SLEEPING)tasks[i].state=PROCESS_EXITED;
}
void process_info(vally_u32 index,vally_process_info *out){
    if(!out)return;
    *out=(vally_process_info){0};
    if(index>=VALLY_PROCESS_COUNT)return;
    process *p=&tasks[index];out->id=index+1;out->state=p->state;out->exception=p->exception;
    if(p->pages){
        vally_u64 *data=(vally_u64 *)(p->pages+5*PAGE);
        out->ticks=data[1];out->messages=data[2];
    }
}
void process_step(void){
    if(!available||current>=0)return;
    vally_u64 now=timer_milliseconds();
    for(vally_u32 n=0;n<VALLY_PROCESS_COUNT;++n){
        vally_u32 i=(next_task+n)%VALLY_PROCESS_COUNT;process *p=&tasks[i];
        if(p->state==PROCESS_SLEEPING&&now>=p->wake)p->state=PROCESS_READY;
        if(p->state!=PROCESS_READY)continue;
        current=(int)i;next_task=(i+1)%VALLY_PROCESS_COUNT;
        tss.rsp[0]=(vally_u64)(p->stack+sizeof(p->stack));
        process_enter(p->frame,p->cr3,p->fx);
        current=-1;
        return;
    }
}
process_frame *process_dispatch(process_frame *f){
    int user=(f->cs&3)==3;
    if(f->vector==32)interrupts_timer_tick();
    if(!user){
        if(f->vector==32)return f;
        process_kernel_exception(f->vector,f->error,&f->rip);
    }
    if(current<0)process_kernel_exception(f->vector,f->error,&f->rip);
    process *p=&tasks[current];p->frame=f;
    /* Never IRET to an untrusted selector, noncanonical address or privileged flags. */
    if(f->rip<USER_BASE||f->rip>=USER_BASE+PAGE||
       f->rsp<USER_BASE+3*PAGE||f->rsp>USER_BASE+7*PAGE){
        p->state=PROCESS_FAULTED;p->exception=13;
        debug("VALLY_PROCESS_BAD_RETURN\\n");return 0;
    }
    f->cs=user_cs;f->ss=user_ss;f->rflags=(f->rflags&0xcd5ULL)|0x202ULL;
    __asm__ volatile("fxsave64 %0":"=m"(p->fx)::"memory");
    if(f->vector==32){p->state=PROCESS_READY;return 0;}
    if(f->vector!=128){
        p->state=PROCESS_FAULTED;p->exception=(vally_u32)f->vector;
        debug("VALLY_PROCESS_FAULT_CONTAINED\n");
#ifdef VALLY_PROCESS_SELFTEST
        if(current==1&&f->vector==14&&(f->error&7)==7)debug("VALLY_PROCESS_WRITE_PROTECTED\n");
#endif
        return 0;
    }
    switch(f->rax){
        case 0:p->state=PROCESS_READY;return 0;
        case 1:p->state=PROCESS_EXITED;debug("VALLY_PROCESS_EXIT\n");return 0;
        case 3:{
            vally_u64 delay=f->rdx>60000?60000:f->rdx;
            p->wake=timer_milliseconds()+delay;p->state=PROCESS_SLEEPING;return 0;
        }
        case 4:{
            f->rax=1;
            if(f->rsi>=1&&f->rsi<=VALLY_PROCESS_COUNT&&f->rsi!=(vally_u64)current+1){
                process *to=&tasks[f->rsi-1];
                if((to->state==PROCESS_READY||to->state==PROCESS_SLEEPING)&&!to->mail_full){
                    to->mail=f->rdx;to->mail_full=1;f->rax=0;
                }
            }
            return f;
        }
        case 5:
            f->rax=1;f->rdx=0;
            if(p->mail_full){
                f->rdx=p->mail;p->mail_full=0;f->rax=0;
#ifdef VALLY_PROCESS_SELFTEST
                if(current==1)debug("VALLY_PROCESS_IPC_OK\n");
#endif
            }
            return f;
        default:f->rax=~0ULL;return f;
    }
}
