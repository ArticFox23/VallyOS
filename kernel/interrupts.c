#include "interrupts.h"
#include "framebuffer.h"
#include "process_internal.h"

#define EXCEPTION_COUNT 32
#define IDT_ENTRY_COUNT 256
#define IDT_INTERRUPT_GATE 0x8e

typedef struct {
    vally_u64 instruction_pointer;
    vally_u64 code_segment;
    vally_u64 flags;
    vally_u64 stack_pointer;
    vally_u64 stack_segment;
} interrupt_frame;

typedef struct {
    vally_u16 offset_low;
    vally_u16 selector;
    vally_u8 ist;
    vally_u8 attributes;
    vally_u16 offset_middle;
    vally_u32 offset_high;
    vally_u32 reserved;
} __attribute__((packed)) idt_entry;

typedef struct {
    vally_u16 limit;
    vally_u64 base;
} __attribute__((packed)) idt_register;

typedef void (*interrupt_handler)(void);

static idt_entry idt[IDT_ENTRY_COUNT] __attribute__((aligned(16)));
static const vally_boot_info *active_boot_info;
static volatile vally_u32 active_crash_context;

static void set_gate(vally_u32 vector, interrupt_handler handler, vally_u16 selector) {
    vally_u64 address = (vally_u64)handler;
    idt[vector].offset_low = (vally_u16)address;
    idt[vector].selector = selector;
    idt[vector].ist = 0;
    idt[vector].attributes = IDT_INTERRUPT_GATE;
    idt[vector].offset_middle = (vally_u16)(address >> 16);
    idt[vector].offset_high = (vally_u32)(address >> 32);
    idt[vector].reserved = 0;
}

static void draw_hex(vally_u32 value, char *text) {
    static const char digits[] = "0123456789ABCDEF";
    for (vally_u32 i = 0; i < 8; ++i)
        text[i] = digits[(value >> ((7 - i) * 4)) & 0xf];
    text[8] = '\0';
}
static void draw_hex64(vally_u64 value,char *text){
    static const char digits[]="0123456789ABCDEF";
    for(vally_u32 i=0;i<16;++i)text[i]=digits[(value>>((15-i)*4))&15];
    text[16]=0;
}
static const char *crash_context_name(vally_u32 context){
    static const char *names[]={"KERNEL","MEMORY","STORAGE","NETWORK","UI"};
    return context<5?names[context]:"UNKNOWN";
}

static __attribute__((noreturn)) void exception_stop(vally_u32 vector,vally_u64 error_code,
                                                               const interrupt_frame *frame){
    vally_u64 cr2=0;
    if(vector==14)__asm__ volatile("mov %%cr2,%0":"=r"(cr2));
    vally_crash_record record={VALLY_CRASH_MAGIC,VALLY_CRASH_VERSION,vector,active_crash_context,
        error_code,frame?frame->instruction_pointer:0,frame?frame->flags:0,cr2,timer_milliseconds()};
    int crash_saved=efi_save_crash_record(&record);
    if(active_boot_info){
        char vector_text[9],error_text[9],rip_text[17],cr2_text[17];
        draw_hex(vector,vector_text);draw_hex((vally_u32)error_code,error_text);
        draw_hex64(record.instruction_pointer,rip_text);draw_hex64(cr2,cr2_text);
        framebuffer_clear(active_boot_info,0x00300018);
        framebuffer_draw_text(active_boot_info,24,24,2,"KERNEL EXCEPTION",0x00ffffff);
        framebuffer_draw_text(active_boot_info,24,58,1,"VECTOR",0x00ffffff);
        framebuffer_draw_text(active_boot_info,72,58,1,vector_text,0x00ffffff);
        framebuffer_draw_text(active_boot_info,24,74,1,"ERROR CODE",0x00ffffff);
        framebuffer_draw_text(active_boot_info,84,74,1,error_text,0x00ffffff);
        framebuffer_draw_text(active_boot_info,24,96,1,"SUBSYSTEM",0x00ffffff);
        framebuffer_draw_text(active_boot_info,84,96,1,crash_context_name(active_crash_context),0x00ffffff);
        framebuffer_draw_text(active_boot_info,24,112,1,"RIP",0x00ffffff);
        framebuffer_draw_text(active_boot_info,48,112,1,rip_text,0x00ffffff);
        if(vector==14){framebuffer_draw_text(active_boot_info,24,128,1,"CR2",0x00ffffff);framebuffer_draw_text(active_boot_info,48,128,1,cr2_text,0x00ffffff);}
        framebuffer_draw_text(active_boot_info,24,active_boot_info->framebuffer.height-14,1,crash_saved?"CRASH SAVED FOR NEXT BOOT":"CRASH SAVE FAILED - SYSTEM HALTED",0x00ffffff);
    }
    for (;;) __asm__ volatile ("cli; hlt");
}

#define DEFINE_EXCEPTION_NO_ERROR(vector) \
    __attribute__((interrupt)) static void exception_##vector(interrupt_frame *frame) { \
        (void)frame; \
        exception_stop(vector,0,frame); \
    }
#define DEFINE_EXCEPTION_ERROR(vector) \
    __attribute__((interrupt)) static void exception_##vector(interrupt_frame *frame, vally_u64 error_code) { \
        (void)frame; \
        exception_stop(vector,error_code,frame); \
    }

DEFINE_EXCEPTION_NO_ERROR(0)
DEFINE_EXCEPTION_NO_ERROR(1)
DEFINE_EXCEPTION_NO_ERROR(2)
DEFINE_EXCEPTION_NO_ERROR(3)
DEFINE_EXCEPTION_NO_ERROR(4)
DEFINE_EXCEPTION_NO_ERROR(5)
DEFINE_EXCEPTION_NO_ERROR(6)
DEFINE_EXCEPTION_NO_ERROR(7)
DEFINE_EXCEPTION_ERROR(8)
DEFINE_EXCEPTION_NO_ERROR(9)
DEFINE_EXCEPTION_ERROR(10)
DEFINE_EXCEPTION_ERROR(11)
DEFINE_EXCEPTION_ERROR(12)
DEFINE_EXCEPTION_ERROR(13)
DEFINE_EXCEPTION_ERROR(14)
DEFINE_EXCEPTION_NO_ERROR(15)
DEFINE_EXCEPTION_NO_ERROR(16)
DEFINE_EXCEPTION_ERROR(17)
DEFINE_EXCEPTION_NO_ERROR(18)
DEFINE_EXCEPTION_NO_ERROR(19)
DEFINE_EXCEPTION_NO_ERROR(20)
DEFINE_EXCEPTION_ERROR(21)
DEFINE_EXCEPTION_NO_ERROR(22)
DEFINE_EXCEPTION_NO_ERROR(23)
DEFINE_EXCEPTION_NO_ERROR(24)
DEFINE_EXCEPTION_NO_ERROR(25)
DEFINE_EXCEPTION_NO_ERROR(26)
DEFINE_EXCEPTION_NO_ERROR(27)
DEFINE_EXCEPTION_NO_ERROR(28)
DEFINE_EXCEPTION_ERROR(29)
DEFINE_EXCEPTION_ERROR(30)
DEFINE_EXCEPTION_NO_ERROR(31)


static volatile vally_u64 tick_count;
static volatile vally_u64 millisecond_count;
static volatile vally_u64 idle_tick_count;
static volatile vally_u32 active_timer_hz = VALLY_TIMER_HZ;
static volatile vally_u32 cpu_idle;

static void port_out(vally_u16 port, vally_u8 value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

static void io_wait(void) {
    port_out(0x80, 0);
}

void interrupts_timer_tick(void) {
    ++tick_count;
    millisecond_count += 1000 / active_timer_hz;
    if (cpu_idle) ++idle_tick_count;
    port_out(0x20, 0x20);
}
static __attribute__((interrupt)) void timer_interrupt(interrupt_frame *frame) {
    (void)frame;
    interrupts_timer_tick();
}

void process_kernel_exception(vally_u64 vector,vally_u64 error,const void *frame){
    exception_stop((vally_u32)vector,error,(const interrupt_frame *)frame);
}

vally_u64 timer_ticks(void) {
    return tick_count;
}

vally_u64 timer_milliseconds(void) {
    return millisecond_count;
}

vally_u32 timer_frequency(void) {
    return active_timer_hz;
}

void timer_set_frequency(vally_u32 hz) {
    if (hz != 20 && hz != 50 && hz != 100) return;
    active_timer_hz = hz;
    vally_u16 divisor = (vally_u16)(1193182 / hz);
    port_out(0x43, 0x36);
    port_out(0x40, (vally_u8)divisor);
    port_out(0x40, (vally_u8)(divisor >> 8));
}

vally_u64 timer_idle_ticks(void) {
    return idle_tick_count;
}

void interrupts_set_idle(vally_u32 idle) {
    cpu_idle = idle != 0;
}

static void remap_pic(void) {
    port_out(0x21, 0xff);
    port_out(0xa1, 0xff);
    port_out(0x20, 0x11); io_wait();
    port_out(0xa0, 0x11); io_wait();
    port_out(0x21, 0x20); io_wait();
    port_out(0xa1, 0x28); io_wait();
    port_out(0x21, 0x04); io_wait();
    port_out(0xa1, 0x02); io_wait();
    port_out(0x21, 0x01); io_wait();
    port_out(0xa1, 0x01); io_wait();
}

static void start_pit(void) {
    active_timer_hz = VALLY_TIMER_HZ;
    vally_u16 divisor = 1193182 / active_timer_hz;
    port_out(0x43, 0x36);
    port_out(0x40, (vally_u8)divisor);
    port_out(0x40, (vally_u8)(divisor >> 8));
}

void interrupts_process_gate(vally_u32 vector,void (*entry)(void),int user){
    vally_u16 selector;
    __asm__ volatile("mov %%cs,%0":"=r"(selector));
    set_gate(vector,entry,selector);
    if(user)idt[vector].attributes=0xee;
}

void interrupts_init(const vally_boot_info *boot_info) {
    static interrupt_handler handlers[EXCEPTION_COUNT] = {
        (interrupt_handler)exception_0, (interrupt_handler)exception_1, (interrupt_handler)exception_2, (interrupt_handler)exception_3,
        (interrupt_handler)exception_4, (interrupt_handler)exception_5, (interrupt_handler)exception_6, (interrupt_handler)exception_7,
        (interrupt_handler)exception_8, (interrupt_handler)exception_9, (interrupt_handler)exception_10, (interrupt_handler)exception_11,
        (interrupt_handler)exception_12, (interrupt_handler)exception_13, (interrupt_handler)exception_14, (interrupt_handler)exception_15,
        (interrupt_handler)exception_16, (interrupt_handler)exception_17, (interrupt_handler)exception_18, (interrupt_handler)exception_19,
        (interrupt_handler)exception_20, (interrupt_handler)exception_21, (interrupt_handler)exception_22, (interrupt_handler)exception_23,
        (interrupt_handler)exception_24, (interrupt_handler)exception_25, (interrupt_handler)exception_26, (interrupt_handler)exception_27,
        (interrupt_handler)exception_28, (interrupt_handler)exception_29, (interrupt_handler)exception_30, (interrupt_handler)exception_31
    };
    vally_u16 code_segment;
    __asm__ volatile ("cli" ::: "memory");
    __asm__ volatile ("mov %%cs, %0" : "=r"(code_segment));
    active_boot_info = boot_info;

    for (vally_u32 vector = 0; vector < EXCEPTION_COUNT; ++vector)
        set_gate(vector, handlers[vector], code_segment);
    set_gate(32, (interrupt_handler)timer_interrupt, code_segment);

    idt_register idtr = {
        .limit = sizeof(idt) - 1,
        .base = (vally_u64)idt
    };
    __asm__ volatile ("lidt %0" : : "m"(idtr) : "memory");

    remap_pic();
    start_pit();
    port_out(0x21, 0xfe);
    port_out(0xa1, 0xff);
    __asm__ volatile ("sti" ::: "memory");
}

void interrupts_set_crash_context(vally_u32 context){active_crash_context=context;}
