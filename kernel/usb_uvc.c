#include "usb_uvc.h"
int usb_uvc_inspect(const vally_u8 *d,vally_u32 n,vally_uvc_info *out){
    if(!d||!out||n<9||d[0]<9||d[1]!=2)return 0;
    vally_u32 total=d[2]|((vally_u32)d[3]<<8);
    if(total<9||total>n)return 0;
    vally_uvc_info info={0};int streaming=0,yuy2=0;
    for(vally_u32 p=0;p<total;){
        if(total-p<2||d[p]<2||d[p]>total-p)return 0;
        unsigned len=d[p],type=d[p+1];
        if(type==4&&len>=9){
            streaming=d[p+5]==0x0e&&d[p+6]==2;yuy2=0;
            if(streaming&&d[p+3]==0)++info.streaming_interfaces;
        }else if(streaming&&type==0x24&&len>=3){
            if(d[p+2]==4&&len>=21){
                ++info.uncompressed_formats;
                yuy2=d[p+5]=='Y'&&d[p+6]=='U'&&d[p+7]=='Y'&&d[p+8]=='2';
            }else if(d[p+2]==5&&yuy2&&len>=26)++info.yuy2_frames;
            else if(d[p+2]==6)yuy2=0;
        }else if(streaming&&type==5&&len>=7&&(d[p+2]&0x80)){
            unsigned transfer=d[p+3]&3;
            if(transfer==1)++info.iso_endpoints;
            if(transfer==2)++info.bulk_endpoints;
        }
        p+=len;
    }
    *out=info;return info.streaming_interfaces!=0;
}
