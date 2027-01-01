#include "framebuffer.h"
#include "memory.h"

static const vally_u8 framebuffer_font[68][7] = {
        {14,17,17,31,17,17,17},
        {30,17,17,30,17,17,30},
        {14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30},
        {31,16,16,30,16,16,31},
        {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15},
        {17,17,17,31,17,17,17},
        {14,4,4,4,4,4,14},
        {7,2,2,2,2,18,12},
        {17,18,20,24,20,18,17},
        {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},
        {17,25,25,21,19,19,17},
        {14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13},
        {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},
        {31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14},
        {17,17,17,17,10,10,4},
        {17,17,17,21,21,21,10},
        {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},
        {31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14},
        {4,12,4,4,4,4,14},
        {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},
        {2,6,10,18,31,2,2},
        {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},
        {31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14},
        {0,0,0,0,0,12,12},{0,0,0,0,0,12,8},{0,12,12,0,12,12,0},{0,12,12,0,12,8,16},
        {4,4,4,4,4,0,4},{14,17,1,2,4,0,4},{0,4,4,31,4,4,0},{0,0,0,31,0,0,0},
        {0,0,31,0,31,0,0},{0,17,10,31,10,17,0},{1,1,2,4,8,16,16},{2,4,8,8,8,4,2},
        {8,4,2,2,2,4,8},{0,0,0,0,0,0,31},{14,8,8,8,8,8,14},{14,2,2,2,2,2,14},
        {4,4,2,0,0,0,0},{10,10,5,0,0,0,0},{14,17,23,21,23,16,14},{10,31,10,10,31,10,0},
        {4,15,20,14,5,30,4},{24,25,2,4,8,19,3},{4,10,17,0,0,0,0},{12,18,20,8,21,18,13},
        {2,4,4,8,4,4,2},{8,4,4,2,4,4,8},{2,4,8,16,8,4,2},{8,4,2,1,2,4,8},
        {4,4,4,4,4,4,4},{0,0,9,22,0,0,0},{8,4,0,0,0,0,0},{16,16,8,4,2,1,1}
    };
static const vally_u8 framebuffer_lower_font[26][7]={
            {0,0,14,1,15,17,15},{16,16,30,17,17,17,30},{0,0,14,16,16,17,14},
            {1,1,15,17,17,17,15},{0,0,14,17,31,16,14},{6,8,8,30,8,8,8},
            {0,15,17,17,15,1,14},{16,16,30,17,17,17,17},{4,0,12,4,4,4,14},
            {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
            {0,0,26,21,21,21,21},{0,0,30,17,17,17,17},{0,0,14,17,17,17,14},
            {0,30,17,17,30,16,16},{0,15,17,17,15,1,1},{0,0,22,25,16,16,16},
            {0,0,15,16,14,1,30},{8,8,30,8,8,9,6},{0,0,17,17,17,19,13},
            {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
            {0,17,17,17,15,1,14},{0,0,31,2,4,8,31}
        };
static const char framebuffer_text_punctuation[]=".,:;!?+-=*/()_[]'\"@#$%^&{}<>|~`\\";

#define GOP_PIXEL_RGB 0
#define GOP_PIXEL_BGR 1

static volatile vally_u32 *render_pixels;
static vally_u32 *presented_pixels;
static vally_u64 render_address,render_page_count;
static int render_active,presented_valid;
static volatile vally_u32 *framebuffer_pixels(const vally_framebuffer_info *fb){
    if(render_active&&render_pixels&&fb&&fb->base_address>=render_address)
        return render_pixels+((fb->base_address-render_address)/sizeof(vally_u32));
    return (volatile vally_u32 *)(vally_u64)fb->base_address;
}
void framebuffer_begin_frame(const vally_boot_info *boot){
    render_active=0;
    if(!boot||!boot->framebuffer.base_address)return;
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u64 pages=(fb->buffer_size+4095U)/4096U;
    if(!render_pixels||pages>render_page_count){
        if(render_pixels)memory_free_pages((vally_u64)render_pixels,render_page_count);
        if(presented_pixels)memory_free_pages((vally_u64)presented_pixels,render_page_count);
        presented_pixels=0;presented_valid=0;
        render_pixels=0;render_page_count=0;
        vally_u64 address=memory_alloc_pages(pages);
        if(!address)return;
        render_address=fb->base_address;render_pixels=(volatile vally_u32 *)(vally_u64)address;render_page_count=pages;
        presented_pixels=(vally_u32 *)(vally_u64)memory_alloc_pages(pages);
    }else if(render_address!=fb->base_address){render_address=fb->base_address;presented_valid=0;}
    if(render_pixels)render_active=1;
}
void framebuffer_end_frame(const vally_boot_info *boot){
    if(!boot||!render_active||!render_pixels){render_active=0;return;}
    const vally_framebuffer_info *fb=&boot->framebuffer;
    volatile vally_u32 *destination=(volatile vally_u32 *)(vally_u64)fb->base_address;
    for(vally_u32 y=0;y<fb->height;++y){
        vally_u64 row=(vally_u64)y*fb->pixels_per_scanline;
        for(vally_u32 x=0;x<fb->width;++x){
            vally_u32 color=render_pixels[row+x];
            if(!presented_pixels||!presented_valid||presented_pixels[row+x]!=color){
                destination[row+x]=color;
                if(presented_pixels)presented_pixels[row+x]=color;
            }
        }
    }
    presented_valid=presented_pixels!=0;
    render_active=0;
}
vally_u32 framebuffer_get_pixel(const vally_boot_info *boot,vally_u32 x,vally_u32 y){
    if(!boot||!boot->framebuffer.base_address)return 0;
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u64 index=(vally_u64)y*fb->pixels_per_scanline+x;
    if(x>=fb->width||y>=fb->height||index>=fb->buffer_size/4)return 0;
    vally_u32 color=framebuffer_pixels(fb)[index];
    if(fb->pixel_format==GOP_PIXEL_RGB)
        color=(color&0xff00ff00)|((color&0x00ff0000)>>16)|((color&0x000000ff)<<16);
    return color;
}

void framebuffer_put_pixel(const vally_boot_info *boot, vally_u32 x, vally_u32 y, vally_u32 color) {
    if (!boot || !boot->framebuffer.base_address) return;
    const vally_framebuffer_info *fb = &boot->framebuffer;
    if (x >= fb->width || y >= fb->height ||
        (vally_u64)y * fb->pixels_per_scanline + x >= fb->buffer_size / 4) return;
    if(!render_active)presented_valid=0;
    volatile vally_u32 *pixels = framebuffer_pixels(fb);
    if (fb->pixel_format == GOP_PIXEL_RGB)
        color = (color & 0xff00ff00) | ((color & 0x00ff0000) >> 16) | ((color & 0x000000ff) << 16);
    pixels[(vally_u64)y * fb->pixels_per_scanline + x] = color;
}

void framebuffer_fill_rect(const vally_boot_info *boot, vally_u32 x, vally_u32 y,
                           vally_u32 width, vally_u32 height, vally_u32 color) {
    if (!boot || !boot->framebuffer.base_address ||
        x >= boot->framebuffer.width || y >= boot->framebuffer.height) return;
    const vally_framebuffer_info *fb = &boot->framebuffer;
    if(!render_active)presented_valid=0;
    if (width > fb->width - x) width = fb->width - x;
    if (height > fb->height - y) height = fb->height - y;
    if (fb->pixel_format == GOP_PIXEL_RGB)
        color = (color & 0xff00ff00) | ((color & 0x00ff0000) >> 16) | ((color & 0x000000ff) << 16);

    volatile vally_u32 *pixels = framebuffer_pixels(fb);
    vally_u64 pixel_limit = fb->buffer_size / sizeof(vally_u32);
    for (vally_u32 row = 0; row < height; ++row) {
        vally_u64 start = (vally_u64)(y + row) * fb->pixels_per_scanline + x;
        if (start >= pixel_limit) break;
        vally_u32 row_width = width;
        if (row_width > pixel_limit - start) row_width = (vally_u32)(pixel_limit - start);
        for (vally_u32 col = 0; col < row_width; ++col)
            pixels[start + col] = color;
    }
}

void framebuffer_draw_text(const vally_boot_info *boot, vally_u32 x, vally_u32 y,
                            vally_u32 scale, const char *text, vally_u32 color) {
    

    if (!boot || !text || scale == 0) return;
    for (vally_u32 i = 0; text[i]; ++i) {
        char ch = text[i];
        
        
        const vally_u8 *glyph=0;
        if(ch>='a'&&ch<='z')glyph=framebuffer_lower_font[ch-'a'];
        else{
            int glyph_index = ch >= 'A' && ch <= 'Z' ? ch - 'A' :
                              ch >= '0' && ch <= '9' ? 26 + ch - '0' : -1;
            if(glyph_index<0)
                for(vally_u32 symbol=0;framebuffer_text_punctuation[symbol];++symbol)
                    if(ch==framebuffer_text_punctuation[symbol]){glyph_index=36+(int)symbol;break;}
            if(glyph_index>=0)glyph=framebuffer_font[glyph_index];
        }
        if (glyph) {
            for (vally_u32 row = 0; row < 7; ++row)
                for (vally_u32 col = 0; col < 5; ++col)
                    if (glyph[row] & (1u << (4 - col)))
                        framebuffer_fill_rect(boot, x + i * 6 * scale + col * scale,
                                              y + row * scale, scale, scale, color);
        }
    }
}

static int framebuffer_text_floor_256(int value){
    return value>=0?value/256:-((-value+255)/256);
}
static vally_u32 framebuffer_font_mask(const vally_u8 *glyph,int x,int y){
    if(x<0||x>=5||y<0||y>=7)return 0;
    return (glyph[y]&(1u<<(4-x)))?255:0;
}
static vally_u32 framebuffer_font_sample(const vally_u8 *glyph,int x_fp,int y_fp){
    int x0=framebuffer_text_floor_256(x_fp),y0=framebuffer_text_floor_256(y_fp);
    vally_u32 fx=(vally_u32)(x_fp-x0*256),fy=(vally_u32)(y_fp-y0*256);
    vally_u32 a=framebuffer_font_mask(glyph,x0,y0);
    vally_u32 b=framebuffer_font_mask(glyph,x0+1,y0);
    vally_u32 c=framebuffer_font_mask(glyph,x0,y0+1);
    vally_u32 d=framebuffer_font_mask(glyph,x0+1,y0+1);
    vally_u32 top=(a*(256-fx)+b*fx)>>8;
    vally_u32 bottom=(c*(256-fx)+d*fx)>>8;
    return (top*(256-fy)+bottom*fy)>>8;
}
void framebuffer_draw_text_aa(const vally_boot_info *boot,vally_u32 x,vally_u32 y,
                              vally_u32 scale,const char *text,vally_u32 color){
    if(!boot||!text||!scale)return;
    for(vally_u32 i=0;text[i];++i){
        char ch=text[i];
        const vally_u8 *glyph=0;
        if(ch>='a'&&ch<='z')glyph=framebuffer_lower_font[ch-'a'];
        else{
            int index=ch>='A'&&ch<='Z'?ch-'A':ch>='0'&&ch<='9'?26+ch-'0':-1;
            if(index<0)for(vally_u32 symbol=0;framebuffer_text_punctuation[symbol];++symbol)
                if(ch==framebuffer_text_punctuation[symbol]){index=36+(int)symbol;break;}
            if(index>=0&&index<68)glyph=framebuffer_font[index];
        }
        if(!glyph)continue;
        for(vally_u32 py=0;py<14*scale;++py){
            int source_y=(int)(((vally_u64)py*256+128)/(2*scale))-128;
            for(vally_u32 px=0;px<10*scale;++px){
                int source_x=(int)(((vally_u64)px*256+128)/(2*scale))-128;
                vally_u32 coverage=framebuffer_font_sample(glyph,source_x,source_y);
                if(!coverage)continue;
                vally_u32 dx=x+i*12*scale+px,dy=y+py;
                vally_u32 under=framebuffer_get_pixel(boot,dx,dy);
                vally_u32 inverse=255-coverage;
                vally_u32 red=(((color>>16)&255)*coverage+((under>>16)&255)*inverse+127)/255;
                vally_u32 green=(((color>>8)&255)*coverage+((under>>8)&255)*inverse+127)/255;
                vally_u32 blue=((color&255)*coverage+(under&255)*inverse+127)/255;
                framebuffer_put_pixel(boot,dx,dy,(red<<16)|(green<<8)|blue);
            }
        }
    }
}

void framebuffer_draw_line(const vally_boot_info *boot, int x0, int y0, int x1, int y1, vally_u32 color) {
    int dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    int sx = x0 < x1 ? 1 : -1;
    int dy_abs = y1 >= y0 ? y1 - y0 : y0 - y1;
    int dy = -dy_abs;
    int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;

    for (;;) {
        if (x0 >= 0 && y0 >= 0)
            framebuffer_put_pixel(boot, (vally_u32)x0, (vally_u32)y0, color);
        if (x0 == x1 && y0 == y1) break;
        int twice_error = 2 * error;
        if (twice_error >= dy) { error += dy; x0 += sx; }
        if (twice_error <= dx) { error += dx; y0 += sy; }
    }
}

void framebuffer_draw_circle(const vally_boot_info *boot, int center_x, int center_y, int radius, vally_u32 color) {
    if (!boot || radius < 0) return;
    int x = radius, y = 0, error = 1 - radius;
    while (x >= y) {
        framebuffer_put_pixel(boot, (vally_u32)(center_x + x), (vally_u32)(center_y + y), color);
        framebuffer_put_pixel(boot, (vally_u32)(center_x + y), (vally_u32)(center_y + x), color);
        framebuffer_put_pixel(boot, (vally_u32)(center_x - y), (vally_u32)(center_y + x), color);
        framebuffer_put_pixel(boot, (vally_u32)(center_x - x), (vally_u32)(center_y + y), color);
        framebuffer_put_pixel(boot, (vally_u32)(center_x - x), (vally_u32)(center_y - y), color);
        framebuffer_put_pixel(boot, (vally_u32)(center_x - y), (vally_u32)(center_y - x), color);
        framebuffer_put_pixel(boot, (vally_u32)(center_x + y), (vally_u32)(center_y - x), color);
        framebuffer_put_pixel(boot, (vally_u32)(center_x + x), (vally_u32)(center_y - y), color);
        ++y;
        if (error < 0) error += 2 * y + 1;
        else { --x; error += 2 * (y - x) + 1; }
    }
}

void framebuffer_fill_circle(const vally_boot_info *boot, int center_x, int center_y, int radius, vally_u32 color) {
    if (!boot || radius < 0) return;
    for (int y = -radius; y <= radius; ++y)
        for (int x = -radius; x <= radius; ++x)
            if (x * x + y * y <= radius * radius)
                framebuffer_put_pixel(boot, (vally_u32)(center_x + x), (vally_u32)(center_y + y), color);
}

void framebuffer_clear(const vally_boot_info *boot, vally_u32 color) {
    if (!boot) return;
    framebuffer_fill_rect(boot, 0, 0, boot->framebuffer.width, boot->framebuffer.height, color);
}

void kernel_panic(const vally_boot_info *boot) {
    if (boot && boot->framebuffer.width && boot->framebuffer.height) {
        framebuffer_clear(boot, 0x00380020);
        vally_u32 size = boot->framebuffer.width < boot->framebuffer.height
            ? boot->framebuffer.width : boot->framebuffer.height;
        vally_u32 center_x = boot->framebuffer.width / 2;
        vally_u32 center_y = boot->framebuffer.height / 2;
        for (vally_u32 i = 0; i < size / 8; ++i) {
            framebuffer_fill_rect(boot, center_x - i, center_y + i, 3, 3, 0x00ffffff);
            framebuffer_fill_rect(boot, center_x + i, center_y + i, 3, 3, 0x00ffffff);
        }
        framebuffer_draw_text(boot, center_x - 72, center_y + size / 8 + 12, 2, "KERNEL PANIC", 0x00ffffff);
    }
    for (;;) __asm__ volatile ("cli; hlt");
}
