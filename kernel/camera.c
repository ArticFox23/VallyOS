#include "camera.h"
#include "fs.h"

/* Bounded UVC YUY2 payload assembler. USB transport is supplied separately. */
#define MAX_W 320U
#define MAX_H 240U
#define FRAME_BYTES (MAX_W*MAX_H*2)
static unsigned char frames[2][FRAME_BYTES],bitmap[54+MAX_W*MAX_H*3];
static vally_u32 width,height,used,front,sequence;
static int mode,fid=-1,ready,bad;
static int saved_scaled;
static unsigned char clamp(int n){return (unsigned char)(n<0?0:n>255?255:n);}
static vally_u32 rgb(int y,int u,int v){
    int c=y-16,d=u-128,e=v-128;if(c<0)c=0;
    unsigned r=clamp((298*c+409*e+128)>>8);
    unsigned g=clamp((298*c-100*d-208*e+128)>>8);
    unsigned b=clamp((298*c+516*d+128)>>8);
    return (r<<16)|(g<<8)|b;
}
int camera_request(void){
    camera_stop();mode=CAMERA_WAITING;return 1;
}
void camera_test_pattern(void){
    camera_stop();mode=CAMERA_TEST;width=MAX_W;height=MAX_H;ready=1;++sequence;
}
void camera_stop(void){
    mode=CAMERA_OFF;width=height=used=0;fid=-1;ready=bad=0;++sequence;
}
int camera_state(void){return mode;}
int camera_uvc_begin(vally_u32 w,vally_u32 h){
    if(mode!=CAMERA_WAITING||!w||!h||w>MAX_W||h>MAX_H||(w&1))return 0;
    width=w;height=h;used=0;fid=-1;bad=ready=0;mode=CAMERA_LIVE;return 1;
}
int camera_uvc_payload(const unsigned char *data,vally_u32 length){
    if(mode!=CAMERA_LIVE||!data||length<2||data[0]<2||data[0]>length)return 0;
    unsigned flags=data[1],frame_id=flags&1,header=data[0];
    if(fid!=(int)frame_id){fid=(int)frame_id;used=0;bad=0;}
    if(flags&0x40)bad=1;
    vally_u32 n=length-header,limit=width*height*2;
    if(n>limit-used)bad=1;
    if(!bad)for(vally_u32 i=0;i<n;++i)frames[front^1][used++]=data[header+i];
    if(flags&2){
        if(!bad&&used==limit){front^=1;ready=1;++sequence;used=0;bad=1;return 1;}
        used=0;bad=1;
    }
    return 0;
}
vally_u32 camera_width(void){return width;}
vally_u32 camera_height(void){return height;}
vally_u32 camera_generation(void){return sequence;}
int camera_has_frame(void){return ready;}
vally_u32 camera_pixel(vally_u32 x,vally_u32 y){
    if(!ready||x>=width||y>=height)return 0;
    if(mode==CAMERA_TEST){
        static const vally_u32 bars[]={0xffffff,0xffff00,0x00ffff,0x00ff00,0xff00ff,0xff0000,0x0000ff,0x000000};
        return bars[(x*8)/width];
    }
    vally_u32 at=(y*width+(x&~1U))*2;
    return rgb(frames[front][at+(x&1?2:0)],frames[front][at+1],frames[front][at+3]);
}
static void put16(unsigned char *p,vally_u32 v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static void put32(unsigned char *p,vally_u32 v){put16(p,v);put16(p+2,v>>16);}
int camera_save(const char *dir,const char *name){
    saved_scaled=0;
    if(!ready||!width||!height)return 0;
    vally_u32 w=width,h=height,stride=(w*3+3)&~3U,size=54+stride*h;
    while(size>fs_max_file_size()&&w>1&&h>1){
        w=(w+1)/2;h=(h+1)/2;stride=(w*3+3)&~3U;size=54+stride*h;
    }
    if(size>fs_max_file_size())return 0;
    if(size>sizeof(bitmap))return 0;
    for(vally_u32 i=0;i<size;++i)bitmap[i]=0;
    bitmap[0]='B';bitmap[1]='M';put32(bitmap+2,size);put32(bitmap+10,54);put32(bitmap+14,40);
    put32(bitmap+18,w);put32(bitmap+22,h);put16(bitmap+26,1);put16(bitmap+28,24);put32(bitmap+34,stride*h);
    for(vally_u32 y=0;y<h;++y)for(vally_u32 x=0;x<w;++x){
        vally_u32 color=camera_pixel(x*width/w,y*height/h),at=54+(h-1-y)*stride+x*3;
        bitmap[at]=(unsigned char)color;bitmap[at+1]=(unsigned char)(color>>8);bitmap[at+2]=(unsigned char)(color>>16);
    }
    int ok=fs_write(dir,name,(const char *)bitmap,size)==size;
    if(ok)saved_scaled=w!=width||h!=height;
    return ok;
}
int camera_saved_scaled(void){return saved_scaled;}
