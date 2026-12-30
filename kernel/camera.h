#ifndef VALLY_CAMERA_H
#define VALLY_CAMERA_H
#include "boot_info.h"
enum { CAMERA_OFF,CAMERA_WAITING,CAMERA_LIVE,CAMERA_TEST };
int camera_request(void);
void camera_test_pattern(void);
void camera_stop(void);
int camera_state(void);
/* USB transport supplies negotiated YUY2 dimensions and complete UVC payloads. */
int camera_uvc_begin(vally_u32 width,vally_u32 height);
int camera_uvc_payload(const unsigned char *data,vally_u32 length);
vally_u32 camera_width(void);
vally_u32 camera_height(void);
vally_u32 camera_generation(void);
int camera_has_frame(void);
vally_u32 camera_pixel(vally_u32 x,vally_u32 y);
int camera_save(const char *directory,const char *name);
int camera_saved_scaled(void);
#endif
