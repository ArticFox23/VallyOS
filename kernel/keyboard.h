#ifndef VALLY_KEYBOARD_H
#define VALLY_KEYBOARD_H

typedef enum {
    VALLY_KEY_NONE,
    VALLY_KEY_LEFT,
    VALLY_KEY_RIGHT,
    VALLY_KEY_UP,
    VALLY_KEY_DOWN,
    VALLY_KEY_ENTER,
    VALLY_KEY_ESCAPE,
    VALLY_KEY_BACKSPACE,
    VALLY_KEY_TAB,
    VALLY_KEY_OPTIONS,
    VALLY_KEY_QUICK_OPTIONS,
    VALLY_KEY_HOME,
    VALLY_KEY_END,
    VALLY_KEY_DELETE,
    VALLY_KEY_START,
    VALLY_KEY_LOCK,
    VALLY_KEY_COPY, VALLY_KEY_CUT, VALLY_KEY_PASTE
} vally_key;

vally_key keyboard_poll(char *character);
int keyboard_cancel_requested(void);
int keyboard_caps_lock_enabled(void);

#endif
