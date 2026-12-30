#include "camera.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char saved[230454];static unsigned size;
static unsigned limit=230454;
vally_u32 fs_max_file_size(void){return limit;}
vally_u32 fs_write(const char *dir,const char *name,const char *data,vally_u32 n){
    (void)dir;(void)name;if(n>sizeof(saved))return 0;memcpy(saved,data,n);size=n;return n;
}
int main(void){
    camera_stop();assert(!camera_has_frame());
    assert(!camera_uvc_begin(2,1));camera_request();
    assert(!camera_uvc_begin(3,1));assert(!camera_uvc_begin(322,1));
    assert(camera_uvc_begin(2,1));
    unsigned char a[]={2,0,16,128},b[]={2,2,235,128};
    assert(!camera_uvc_payload(a,sizeof(a)));assert(camera_uvc_payload(b,sizeof(b)));
    assert(camera_has_frame()&&camera_pixel(0,0)==0&&camera_pixel(1,0)==0xffffff);
    unsigned char bad[]={2,0x43,16,128,235,128};
    assert(!camera_uvc_payload(bad,sizeof(bad)));
    assert(camera_save("DOCUMENTS","TEST.BMP")&&size==62&&saved[0]=='B'&&saved[1]=='M');
    camera_test_pattern();assert(camera_has_frame()&&camera_width()==320);
    assert(camera_save("DOCUMENTS","TEST.BMP")&&size==230454);
    limit=4096;
    assert(camera_save("DOCUMENTS","TEST.BMP")&&size<=limit&&camera_saved_scaled());
    camera_stop();assert(!camera_has_frame());
    puts("Camera payload and BMP checks passed");return 0;
}
