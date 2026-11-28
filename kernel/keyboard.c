#include "keyboard.h"

typedef unsigned char u8;
typedef unsigned short u16;

static u8 read_port(u16 port) {
    u8 value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

vally_key keyboard_poll(void) {
    static int extended = 0;
    static int released = 0;

    if (!(read_port(0x64) & 1)) return VALLY_KEY_NONE;
    u8 code = read_port(0x60);

    if (code == 0xe0) {
        extended = 1;
        return VALLY_KEY_NONE;
    }
    if (code == 0xf0) {
        released = 1;
        return VALLY_KEY_NONE;
    }
    if (released || (code & 0x80)) {
        released = 0;
        extended = 0;
        return VALLY_KEY_NONE;
    }

    if (!extended) return VALLY_KEY_NONE;
    extended = 0;

    switch (code) {
        case 0x4b: case 0x6b: return VALLY_KEY_LEFT;
        case 0x4d: case 0x74: return VALLY_KEY_RIGHT;
        case 0x48: case 0x75: return VALLY_KEY_UP;
        case 0x50: case 0x72: return VALLY_KEY_DOWN;
        default: return VALLY_KEY_NONE;
    }
}
