#ifndef VALLY_MOUSE_H
#define VALLY_MOUSE_H

#include "boot_info.h"

typedef struct {
    vally_u32 x;
    vally_u32 y;
    vally_u32 buttons;
} vally_mouse_state;

int mouse_init(void);
int mouse_poll(vally_mouse_state *state, vally_u32 width, vally_u32 height);

#endif
