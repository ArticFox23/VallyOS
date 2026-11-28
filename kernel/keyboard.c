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
    static vally_key held_key = VALLY_KEY_NONE;

    u8 status = read_port(0x64);
    if (!(status & 1)) return VALLY_KEY_NONE;
    u8 code = read_port(0x60);
    if (status & 0x20) return VALLY_KEY_NONE;

    if (code == 0xe0) {
        extended = 1;
        released = 0;
        return VALLY_KEY_NONE;
    }
    if (code == 0xf0) {
        released = 1;
        return VALLY_KEY_NONE;
    }

    int is_release = released || (code & 0x80);
    released = 0;
    if (code & 0x80) code &= 0x7f;
    vally_key key = VALLY_KEY_NONE;
    if (extended) {
        switch (code) {
            case 0x4b: case 0x6b: key = VALLY_KEY_LEFT; break;
            case 0x4d: case 0x74: key = VALLY_KEY_RIGHT; break;
            case 0x48: case 0x75: key = VALLY_KEY_UP; break;
            case 0x50: case 0x72: key = VALLY_KEY_DOWN; break;
            default: break;
        }
    } else {
        switch (code) {
            case 0x1c: case 0x5a: key = VALLY_KEY_ENTER; break;
            case 0x01: case 0x76: key = VALLY_KEY_ESCAPE; break;
            default: break;
        }
    }
    extended = 0;

    if (key == VALLY_KEY_NONE) return key;
    if (is_release) {
        if (held_key == key) held_key = VALLY_KEY_NONE;
        return VALLY_KEY_NONE;
    }
    if (held_key == key) return VALLY_KEY_NONE;
    held_key = key;
    return key;
}
