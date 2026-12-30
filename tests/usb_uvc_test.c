#include "usb_uvc.h"
#include <assert.h>
int main(void){
    unsigned char d[65]={[0]=9,[1]=2,[2]=65,[9]=9,[10]=4,[14]=0x0e,[15]=2,
        [18]=21,[19]=0x24,[20]=4,[23]='Y',[24]='U',[25]='Y',[26]='2',
        [39]=26,[40]=0x24,[41]=5};
    vally_uvc_info info;
    assert(usb_uvc_inspect(d,sizeof(d),&info));
    assert(info.streaming_interfaces==1&&info.yuy2_frames==1);
    d[9]=0;assert(!usb_uvc_inspect(d,sizeof(d),&info));
    return 0;
}
