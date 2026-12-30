#ifndef VALLY_USB_OHCI_H
#define VALLY_USB_OHCI_H
#include "boot_info.h"
#include "usb_uvc.h"

typedef struct {
    vally_u16 vendor,product;
    vally_u8 address,port,device_class,interface_class,configuration;
    vally_uvc_info video;
} vally_usb_device;

/* Root-port OHCI enumeration. Transfers are serialized and limited to 512 bytes. */
int usb_ohci_scan(void);
enum { USB_HOST_UHCI=1, USB_HOST_OHCI=2, USB_HOST_EHCI=4, USB_HOST_XHCI=8 };
/* PCI inventory only. Does not reset or take ownership of other controllers. */
vally_u32 usb_host_types(void);
vally_u32 usb_ohci_count(void);
int usb_ohci_device(vally_u32 index,vally_usb_device *out);
int usb_ohci_control(vally_u8 address,vally_u8 endpoint_size,
                     const vally_u8 setup[8],void *data,vally_u32 length);
#endif
