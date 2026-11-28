#include "interrupts.h"
#include "framebuffer.h"

#define EXCEPTION_COUNT 32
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

static idt_entry idt[EXCEPTION_COUNT] __attribute__((aligned(16)));
static const vally_boot_info *active_boot_info;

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

static __attribute__((noreturn)) void exception_stop(vally_u32 vector, vally_u64 error_code) {
    if (active_boot_info) {
        char vector_text[9], error_text[9];
        draw_hex(vector, vector_text);
        draw_hex((vally_u32)error_code, error_text);
        framebuffer_clear(active_boot_info, 0x00300018);
        framebuffer_draw_text(active_boot_info, 24, 24, 2, "KERNEL EXCEPTION", 0x00ffffff);
        framebuffer_draw_text(active_boot_info, 24, 58, 1, "VECTOR", 0x00ffffff);
        framebuffer_draw_text(active_boot_info, 72, 58, 1, vector_text, 0x00ffffff);
        framebuffer_draw_text(active_boot_info, 24, 74, 1, "ERROR CODE", 0x00ffffff);
        framebuffer_draw_text(active_boot_info, 84, 74, 1, error_text, 0x00ffffff);
        framebuffer_draw_text(active_boot_info, 24, 104, 1, "SYSTEM HALTED", 0x00ffffff);
    }
    for (;;) __asm__ volatile ("cli; hlt");
}

#define DEFINE_EXCEPTION_NO_ERROR(vector) \
    __attribute__((interrupt)) static void exception_##vector(interrupt_frame *frame) { \
        (void)frame; \
        exception_stop(vector, 0); \
    }
#define DEFINE_EXCEPTION_ERROR(vector) \
    __attribute__((interrupt)) static void exception_##vector(interrupt_frame *frame, vally_u64 error_code) { \
        (void)frame; \
        exception_stop(vector, error_code); \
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

void interrupts_init(const vally_boot_info *boot_info) {
    static interrupt_handler handlers[EXCEPTION_COUNT] = {
        exception_0, exception_1, exception_2, exception_3,
        exception_4, exception_5, exception_6, exception_7,
        exception_8, exception_9, exception_10, exception_11,
        exception_12, exception_13, exception_14, exception_15,
        exception_16, exception_17, exception_18, exception_19,
        exception_20, exception_21, exception_22, exception_23,
        exception_24, exception_25, exception_26, exception_27,
        exception_28, exception_29, exception_30, exception_31
    };
    vally_u16 code_segment;
    __asm__ volatile ("mov %%cs, %0" : "=r"(code_segment));
    active_boot_info = boot_info;

    for (vally_u32 vector = 0; vector < EXCEPTION_COUNT; ++vector)
        set_gate(vector, handlers[vector], code_segment);

    idt_register idtr = {
        .limit = sizeof(idt) - 1,
        .base = (vally_u64)idt
    };
    __asm__ volatile ("lidt %0" : : "m"(idtr));
}
