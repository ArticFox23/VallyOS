#include "mouse.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

static u8 in8(u16 port) {
    u8 value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void out8(u16 port, u8 value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

static int wait_input_clear(void) {
    for (u32 i = 0; i < 100000; ++i)
        if (!(in8(0x64) & 2)) return 1;
    return 0;
}

static int wait_mouse_byte(u8 *value) {
    for (u32 i = 0; i < 100000; ++i) {
        u8 status = in8(0x64);
        if ((status & 0x21) == 0x21) {
            *value = in8(0x60);
            return 1;
        }
    }
    return 0;
}

static int send_mouse_command(u8 command) {
    u8 response;
    if (!wait_input_clear()) return 0;
    out8(0x64, 0xd4);
    if (!wait_input_clear()) return 0;
    out8(0x60, command);
    return wait_mouse_byte(&response) && response == 0xfa;
}

int mouse_init(void) {
    if (!wait_input_clear()) return 0;
    out8(0x64, 0xa8);
    return send_mouse_command(0xf4);
}

int mouse_poll(vally_mouse_state *state, u32 width, u32 height) {
    static u8 packet[3];
    static u32 packet_index;
    if (!state || !width || !height) return 0;

    u8 status = in8(0x64);
    if (!(status & 1) || !(status & 0x20)) return 0;
    u8 value = in8(0x60);
    if (packet_index == 0 && !(value & 0x08)) return 0;
    packet[packet_index++] = value;
    if (packet_index < 3) return 0;
    packet_index = 0;

    if (packet[0] & 0xc0) return 0;
    int dx = (signed char)packet[1];
    int dy = -(signed char)packet[2];
    int x = (int)state->x + dx;
    int y = (int)state->y + dy;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= (int)width) x = (int)width - 1;
    if (y >= (int)height) y = (int)height - 1;
    state->x = (u32)x;
    state->y = (u32)y;
    state->buttons = packet[0] & 7;
    return 1;
}
