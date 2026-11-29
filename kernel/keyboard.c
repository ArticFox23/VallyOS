#include "keyboard.h"

typedef unsigned char u8;
typedef unsigned short u16;

static u8 read_port(u16 port) {
    u8 value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static char key_character(u8 code, int scan_set) {
    if (scan_set == 2) {
        switch (code) {
            case 0x16: return '1'; case 0x1e: return '2'; case 0x26: return '3';
            case 0x25: return '4'; case 0x2e: return '5'; case 0x36: return '6';
            case 0x3d: return '7'; case 0x3e: return '8'; case 0x46: return '9';
            case 0x45: return '0';
            case 0x15: return 'q'; case 0x1d: return 'w'; case 0x24: return 'e';
            case 0x2d: return 'r'; case 0x2c: return 't'; case 0x35: return 'y';
            case 0x3c: return 'u'; case 0x43: return 'i'; case 0x44: return 'o';
            case 0x4d: return 'p'; case 0x1c: return 'a'; case 0x1b: return 's';
            case 0x23: return 'd'; case 0x2b: return 'f'; case 0x34: return 'g';
            case 0x33: return 'h'; case 0x3b: return 'j'; case 0x42: return 'k';
            case 0x4b: return 'l'; case 0x1a: return 'z'; case 0x22: return 'x';
            case 0x21: return 'c'; case 0x2a: return 'v'; case 0x32: return 'b';
            case 0x31: return 'n'; case 0x3a: return 'm';
            default: return 0;
        }
    }
    switch (code) {
        case 0x02: return '1'; case 0x03: return '2'; case 0x04: return '3';
        case 0x05: return '4'; case 0x06: return '5'; case 0x07: return '6';
        case 0x08: return '7'; case 0x09: return '8'; case 0x0a: return '9';
        case 0x0b: return '0';
        case 0x10: return 'q'; case 0x11: return 'w'; case 0x12: return 'e';
        case 0x13: return 'r'; case 0x14: return 't'; case 0x15: return 'y';
        case 0x16: return 'u'; case 0x17: return 'i'; case 0x18: return 'o';
        case 0x19: return 'p'; case 0x1e: return 'a'; case 0x1f: return 's';
        case 0x20: return 'd'; case 0x21: return 'f'; case 0x22: return 'g';
        case 0x23: return 'h'; case 0x24: return 'j'; case 0x25: return 'k';
        case 0x26: return 'l'; case 0x2c: return 'z'; case 0x2d: return 'x';
        case 0x2e: return 'c'; case 0x2f: return 'v'; case 0x30: return 'b';
        case 0x31: return 'n'; case 0x32: return 'm';
        default: return 0;
    }
}

vally_key keyboard_poll(char *character) {
    static int extended = 0;
    static int released = 0;
    static int scan_set = 0;
    static vally_key held_key = VALLY_KEY_NONE;
    if (character) *character = 0;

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
        scan_set = 2;
        released = 1;
        return VALLY_KEY_NONE;
    }

    int is_release = released || (scan_set != 2 && (code & 0x80));
    released = 0;
    if (code & 0x80) code &= 0x7f;

    vally_key key = VALLY_KEY_NONE;
    char typed = 0;
    if (extended) {
        switch (code) {
            case 0x4b: key = VALLY_KEY_LEFT; scan_set = 1; break;
            case 0x6b: key = VALLY_KEY_LEFT; scan_set = 2; break;
            case 0x4d: key = VALLY_KEY_RIGHT; scan_set = 1; break;
            case 0x74: key = VALLY_KEY_RIGHT; scan_set = 2; break;
            case 0x48: key = VALLY_KEY_UP; scan_set = 1; break;
            case 0x75: key = VALLY_KEY_UP; scan_set = 2; break;
            case 0x50: key = VALLY_KEY_DOWN; scan_set = 1; break;
            case 0x72: key = VALLY_KEY_DOWN; scan_set = 2; break;
            default: break;
        }
    } else {
        typed = key_character(code, scan_set);
        if (scan_set == 2) {
            if (code == 0x5a) key = VALLY_KEY_ENTER;
            else if (code == 0x76) key = VALLY_KEY_ESCAPE;
            else if (code == 0x66) key = VALLY_KEY_BACKSPACE;
            else if (code == 0x0d) key = VALLY_KEY_TAB;
            else if (code == 0x06) key = VALLY_KEY_OPTIONS;
        } else {
            if (code == 0x1c) key = VALLY_KEY_ENTER;
            else if (code == 0x01) key = VALLY_KEY_ESCAPE;
            else if (code == 0x0e) key = VALLY_KEY_BACKSPACE;
            else if (code == 0x0f) key = VALLY_KEY_TAB;
            else if (code == 0x3c) key = VALLY_KEY_OPTIONS;
        }
    }
    extended = 0;

    if (key == VALLY_KEY_NONE && typed && !is_release) {
        if (character) *character = typed;
        return VALLY_KEY_NONE;
    }
    if (key == VALLY_KEY_NONE) return key;
    if (is_release) {
        if (held_key == key) held_key = VALLY_KEY_NONE;
        return VALLY_KEY_NONE;
    }
    if (held_key == key) return VALLY_KEY_NONE;
    held_key = key;
    return key;
}
