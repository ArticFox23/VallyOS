#include <assert.h>
#include "ui_scale.h"

int main(void){
    const vally_u32 sizes[][2]={{800,600},{1024,768},{1280,720},{1920,1080}};
    const vally_u32 scales[]={75,100,125,150};
    assert(!vally_ui_scale_supported(99));
    assert(vally_ui_pixels(100,99)==100);
    assert(vally_ui_pixels(1,150)==2);
    for(unsigned s=0;s<sizeof(sizes)/sizeof(sizes[0]);++s){
        for(unsigned p=0;p<sizeof(scales)/sizeof(scales[0]);++p){
            vally_u32 width=sizes[s][0],bottom=sizes[s][1]-vally_ui_pixels(40,scales[p]);
            vally_desktop_grid g=vally_ui_desktop_grid(width,scales[p]);
            for(vally_u32 pixel=0;pixel<width;++pixel){
                vally_u32 unit=vally_ui_logical_at_pixel(pixel,scales[p]);
                assert(vally_ui_pixels(unit,scales[p])<=pixel);
                assert(vally_ui_pixels(unit+1,scales[p])>pixel);
            }
            assert(g.columns&&g.cell_width&&g.cell_height);
            assert(g.hit_width<=g.cell_width&&g.hit_height<=g.cell_height);
            assert(vally_ui_desktop_hit(&g,width,bottom,g.left,g.top)==0);
            assert(vally_ui_desktop_hit(&g,width,bottom,g.left+g.hit_width-1,g.top+g.hit_height-1)==0);
            assert(vally_ui_desktop_hit(&g,width,bottom,g.left+g.hit_width,g.top)==-1);
            assert(vally_ui_desktop_hit(&g,width,bottom,g.left,g.top+g.hit_height)==-1);
            assert(vally_ui_desktop_hit(&g,width,bottom,g.left,g.top+g.cell_height)==(int)g.columns);
            assert(vally_ui_desktop_hit(&g,width,bottom,g.left,bottom)==-1);
        }
    }
    return 0;
}
