#ifndef VALLY_USB_UVC_H
#define VALLY_USB_UVC_H
#include "boot_info.h"
typedef struct {
    vally_u32 streaming_interfaces,uncompressed_formats,yuy2_frames;
    vally_u32 bulk_endpoints,iso_endpoints;
} vally_uvc_info;
/* Parse a complete USB configuration descriptor without accessing hardware. */
int usb_uvc_inspect(const vally_u8 *descriptor,vally_u32 length,vally_uvc_info *info);
#endif
