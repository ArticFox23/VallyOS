#ifndef VALLY_UI_SCALE_H
#define VALLY_UI_SCALE_H
#include "boot_info.h"

/* Logical UI units are measured at 100%. Scale edges from the origin so
   neighbouring cells share the same rounded boundary. */
#define VALLY_UI_SCALE_DEFAULT 100U
static inline int vally_ui_scale_supported(vally_u32 percent){
    return percent==75||percent==90||percent==100||percent==110||
           percent==125||percent==150||percent==175||percent==200;
}
static inline vally_u32 vally_ui_pixels(vally_u32 units,vally_u32 percent){
    if(!vally_ui_scale_supported(percent))percent=VALLY_UI_SCALE_DEFAULT;
    vally_u64 value=((vally_u64)units*percent+50U)/100U;
    return value>0xffffffffULL?0xffffffffU:(vally_u32)value;
}
/* Map a physical pixel back to the last logical edge at or before it.
   At scales below 100%, multiple logical edges can share a pixel. */
static inline vally_u32 vally_ui_logical_at_pixel(vally_u32 pixel,vally_u32 percent){
    if(!vally_ui_scale_supported(percent))percent=VALLY_UI_SCALE_DEFAULT;
    vally_u64 value=((vally_u64)pixel*100U+49U)/percent;
    return value>0xffffffffULL?0xffffffffU:(vally_u32)value;
}
typedef struct {
    vally_u32 left,top,cell_width,cell_height,hit_width,hit_height,columns;
} vally_desktop_grid;
static inline vally_desktop_grid vally_ui_desktop_grid(vally_u32 width,vally_u32 percent){
    vally_desktop_grid grid;
    grid.left=vally_ui_pixels(10,percent);
    grid.top=vally_ui_pixels(50,percent);
    grid.cell_width=vally_ui_pixels(92,percent);
    grid.cell_height=vally_ui_pixels(82,percent);
    grid.hit_width=vally_ui_pixels(76,percent);
    grid.hit_height=vally_ui_pixels(72,percent);
    vally_u32 margins=grid.left*2;
    grid.columns=width>margins?(width-margins)/grid.cell_width:1;
    if(!grid.columns)grid.columns=1;
    return grid;
}
/* Return a cell index only inside its clickable rectangle. */
static inline int vally_ui_desktop_hit(const vally_desktop_grid *grid,
                                       vally_u32 width,vally_u32 bottom,
                                       vally_u32 x,vally_u32 y){
    if(!grid||!grid->cell_width||!grid->cell_height||!grid->columns||
       x>=width||x<grid->left||y<grid->top||y>=bottom)return -1;
    vally_u32 col=(x-grid->left)/grid->cell_width,row=(y-grid->top)/grid->cell_height;
    if(col>=grid->columns||(x-grid->left)%grid->cell_width>=grid->hit_width||
       (y-grid->top)%grid->cell_height>=grid->hit_height)return -1;
    vally_u64 index=(vally_u64)row*grid->columns+col;
    return index>0x7fffffffULL?-1:(int)index;
}
#endif
