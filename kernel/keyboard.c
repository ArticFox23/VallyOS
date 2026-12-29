#include "keyboard.h"

static int caps_lock_state;
static int deferred_event;
static vally_key deferred_key;
static char deferred_character;
int keyboard_caps_lock_enabled(void){return caps_lock_state;}

typedef unsigned char u8;
typedef unsigned short u16;

static u8 read_port(u16 port) {
    u8 value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static char key_character(u8 code, int set2) {
    if (set2) {
        switch (code) {
            case 0x16:return '1';case 0x1e:return '2';case 0x26:return '3';case 0x25:return '4';
            case 0x2e:return '5';case 0x36:return '6';case 0x3d:return '7';case 0x3e:return '8';
            case 0x46:return '9';case 0x45:return '0';
            case 0x15:return 'q';case 0x1d:return 'w';case 0x24:return 'e';case 0x2d:return 'r';
            case 0x2c:return 't';case 0x35:return 'y';case 0x3c:return 'u';case 0x43:return 'i';
            case 0x44:return 'o';case 0x4d:return 'p';case 0x1c:return 'a';case 0x1b:return 's';
            case 0x23:return 'd';case 0x2b:return 'f';case 0x34:return 'g';case 0x33:return 'h';
            case 0x3b:return 'j';case 0x42:return 'k';case 0x4b:return 'l';case 0x1a:return 'z';
            case 0x22:return 'x';case 0x21:return 'c';case 0x2a:return 'v';case 0x32:return 'b';
            case 0x31:return 'n';case 0x3a:return 'm';
            case 0x29:return ' ';
            case 0x4e:return '-';case 0x55:return '=';case 0x54:return '[';case 0x5b:return ']';
            case 0x4c:return ';';case 0x52:return '\'';case 0x0e:return '`';case 0x5d:return '\\';
            case 0x41:return ',';case 0x49:return '.';case 0x4a:return '/';
            default:return 0;
        }
    }
    switch (code) {
        case 0x02:return '1';case 0x03:return '2';case 0x04:return '3';case 0x05:return '4';
        case 0x06:return '5';case 0x07:return '6';case 0x08:return '7';case 0x09:return '8';
        case 0x0a:return '9';case 0x0b:return '0';
        case 0x10:return 'q';case 0x11:return 'w';case 0x12:return 'e';case 0x13:return 'r';
        case 0x14:return 't';case 0x15:return 'y';case 0x16:return 'u';case 0x17:return 'i';
        case 0x18:return 'o';case 0x19:return 'p';case 0x1e:return 'a';case 0x1f:return 's';
        case 0x20:return 'd';case 0x21:return 'f';case 0x22:return 'g';case 0x23:return 'h';
        case 0x24:return 'j';case 0x25:return 'k';case 0x26:return 'l';case 0x2c:return 'z';
        case 0x2d:return 'x';case 0x2e:return 'c';case 0x2f:return 'v';case 0x30:return 'b';
        case 0x31:return 'n';case 0x32:return 'm';case 0x39:return ' ';
        case 0x0c:return '-';case 0x0d:return '=';case 0x1a:return '[';case 0x1b:return ']';
        case 0x27:return ';';case 0x28:return '\'';case 0x29:return '`';case 0x2b:return '\\';
        case 0x33:return ',';case 0x34:return '.';case 0x35:return '/';
        default:return 0;
    }
}

static char shifted_symbol(char ch) {
    switch(ch){
        case '1':return '!';case '2':return '@';case '3':return '#';case '4':return '$';
        case '5':return '%';case '6':return '^';case '7':return '&';case '8':return '*';
        case '9':return '(';case '0':return ')';case '-':return '_';case '=':return '+';
        case '[':return '{';case ']':return '}';case ';':return ':';case '\'':return '"';
        case '`':return '~';case '\\':return '|';case ',':return '<';case '.':return '>';
        case '/':return '?';default:return ch;
    }
}

vally_key keyboard_poll(char *character) {
    static int extended, released, scan_set, left_shift, right_shift, windows_key_down, ctrl;
    static vally_key held_key = VALLY_KEY_NONE;
    if (character) *character = 0;
    if(deferred_event){deferred_event=0;if(character)*character=deferred_character;return deferred_key;}

    u8 status = read_port(0x64);
    if (!(status & 1) || (status & 0x20)) return VALLY_KEY_NONE;
    u8 code = read_port(0x60);
    if (code == 0xe0) { extended = 1; released = 0; return VALLY_KEY_NONE; }
    if (code == 0xf0) { scan_set = 2; released = 1; return VALLY_KEY_NONE; }

    int is_release = released || (scan_set != 2 && (code & 0x80));
    released = 0;
    if (code & 0x80) code &= 0x7f;

    if ((!extended&&((scan_set==2&&code==0x14)||(scan_set!=2&&code==0x1d))) ||
        (extended&&((scan_set==2&&code==0x14)||(scan_set!=2&&code==0x1d)))) {
        ctrl=!is_release;extended=0;return VALLY_KEY_NONE;
    }
    if (!extended) {
        if (scan_set == 2 && (code == 0x12 || code == 0x59)) {
            if (code == 0x12) left_shift = !is_release; else right_shift = !is_release;
            return VALLY_KEY_NONE;
        }
        if (scan_set != 2 && (code == 0x2a || code == 0x36)) {
            if (code == 0x2a) left_shift = !is_release; else right_shift = !is_release;
            return VALLY_KEY_NONE;
        }
        if (!is_release && ((scan_set == 2 && code == 0x58) || (scan_set != 2 && code == 0x3a))) {
            caps_lock_state = !caps_lock_state;
            return VALLY_KEY_NONE;
        }
    }

    vally_key key = VALLY_KEY_NONE;
    char typed = 0;
    if (extended) {
        if((scan_set==2&&(code==0x1f||code==0x27))||(scan_set!=2&&(code==0x5b||code==0x5c))){
            windows_key_down=!is_release;extended=0;return VALLY_KEY_NONE;
        }
        switch (code) {
            case 0x4b:key=VALLY_KEY_LEFT;scan_set=1;break;
            case 0x6b:key=VALLY_KEY_LEFT;scan_set=2;break;
            case 0x4d:key=VALLY_KEY_RIGHT;scan_set=1;break;
            case 0x74:key=VALLY_KEY_RIGHT;scan_set=2;break;
            case 0x48:key=VALLY_KEY_UP;scan_set=1;break;
            case 0x75:key=VALLY_KEY_UP;scan_set=2;break;
            case 0x50:key=VALLY_KEY_DOWN;scan_set=1;break;
            case 0x47:key=VALLY_KEY_HOME;scan_set=1;break;
            case 0x4f:key=VALLY_KEY_END;scan_set=1;break;
            case 0x53:key=VALLY_KEY_DELETE;scan_set=1;break;
            case 0x5b:key=VALLY_KEY_START;scan_set=1;break;
            case 0x5c:key=VALLY_KEY_START;scan_set=1;break;
            case 0x72:key=VALLY_KEY_DOWN;scan_set=2;break;
            case 0x6c:key=VALLY_KEY_HOME;scan_set=2;break;
            case 0x69:key=VALLY_KEY_END;scan_set=2;break;
            case 0x71:key=VALLY_KEY_DELETE;scan_set=2;break;
            case 0x1f:key=VALLY_KEY_START;scan_set=2;break;
            case 0x27:key=VALLY_KEY_START;scan_set=2;break;
            default:break;
        }
    } else {
        typed=key_character(code,scan_set==2);
        if (scan_set == 2) {
            if (code==0x5a)key=VALLY_KEY_ENTER;
            else if (code==0x76)key=VALLY_KEY_ESCAPE;
            else if (code==0x66)key=VALLY_KEY_BACKSPACE;
            else if (code==0x0d)key=VALLY_KEY_TAB;
            else if (code==0x06)key=VALLY_KEY_OPTIONS;
        } else {
            if (code==0x1c)key=VALLY_KEY_ENTER;
            else if (code==0x01)key=VALLY_KEY_ESCAPE;
            else if (code==0x0e)key=VALLY_KEY_BACKSPACE;
            else if (code==0x0f)key=VALLY_KEY_TAB;
            else if (code==0x3c)key=VALLY_KEY_OPTIONS;
            else if (code==0x3d)key=VALLY_KEY_QUICK_OPTIONS;
        }
    }
    extended=0;

    if(ctrl&&!is_release&&key==VALLY_KEY_NONE){
        if(typed=='c')return VALLY_KEY_COPY;
        if(typed=='x')return VALLY_KEY_CUT;
        if(typed=='v')return VALLY_KEY_PASTE;
    }
    if (key==VALLY_KEY_NONE&&typed=='l'&&windows_key_down&&!is_release){key=VALLY_KEY_LOCK;typed=0;}
    if (key==VALLY_KEY_NONE&&typed&&!is_release) {
        int upper=left_shift||right_shift;
        if ((typed>='a'&&typed<='z') && (upper!=caps_lock_state))
            typed=(char)(typed-'a'+'A');
        else if (upper) typed=shifted_symbol(typed);
        if(character)*character=typed;
        return VALLY_KEY_NONE;
    }
    if (key==VALLY_KEY_NONE)return key;
    if (is_release) { if (held_key==key)held_key=VALLY_KEY_NONE; return VALLY_KEY_NONE; }
    if (held_key==key)return VALLY_KEY_NONE;
    held_key=key;
    return key;
}

int keyboard_cancel_requested(void){
    char character=0;vally_key key=keyboard_poll(&character);
    if(key==VALLY_KEY_ESCAPE)return 1;
    if((key!=VALLY_KEY_NONE||character)&&!deferred_event){
        deferred_key=key;deferred_character=character;deferred_event=1;
    }
    return 0;
}