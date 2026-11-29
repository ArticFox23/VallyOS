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

static u32 packet_size = 3;

int mouse_init(void) {
    if (!wait_input_clear()) return 0;
    out8(0x64, 0xa8);
    if (!send_mouse_command(0xf5) || !send_mouse_command(0xf6)) return 0;
    if (send_mouse_command(0xf2)) {
        u8 id;
        if (wait_mouse_byte(&id) && (id == 3 || id == 4)) packet_size = 4;
    }
    return send_mouse_command(0xf4);
}

int mouse_poll(vally_mouse_state *state, u32 width, u32 height) {
    static u8 packet[4];
    static u32 packet_index;
    int updated = 0;
    if (!state || !width || !height) return 0;

    /* Drain queued auxiliary bytes so they cannot block keyboard polling. */
    for (u32 drained = 0; drained < 16; ++drained) {
        u8 status = in8(0x64);
        if (!(status & 1) || !(status & 0x20)) break;
        u8 value = in8(0x60);
        if (packet_index == 0 && !(value & 0x08)) continue;
        packet[packet_index++] = value;
        if (packet_index < packet_size) continue;
        packet_index = 0;

        if (packet[0] & 0xc0) continue;
        int dx = (signed char)packet[1];
        int dy = -(signed char)packet[2];
        if (packet[0] & 0x40) dx = packet[0] & 0x10 ? -255 : 255;
        if (packet[0] & 0x80) dy = packet[0] & 0x20 ? 255 : -255;
        int x = (int)state->x + dx;
        int y = (int)state->y + dy;
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x >= (int)width) x = (int)width - 1;
        if (y >= (int)height) y = (int)height - 1;
        state->x = (u32)x;
        state->y = (u32)y;
        state->buttons = packet[0] & 7;
        updated = 1;
    }
    return updated;
}
