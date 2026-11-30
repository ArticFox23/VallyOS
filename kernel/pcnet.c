#include "pcnet.h"

#define PCI_CONFIG_ADDRESS 0x0cf8
#define PCI_CONFIG_DATA    0x0cfc
#define PCNET_VENDOR       0x1022
#define PCNET_DEVICE       0x2000

static vally_u16 adapter_port;

static void pci_write_address(vally_u32 address) {
    __asm__ volatile ("outl %0, %1" : : "a"(address), "Nd"((vally_u16)PCI_CONFIG_ADDRESS));
}
static vally_u32 pci_read(vally_u8 bus,vally_u8 device,vally_u8 function,vally_u8 offset) {
    vally_u32 address=0x80000000U|((vally_u32)bus<<16)|((vally_u32)device<<11)|
                      ((vally_u32)function<<8)|(offset&0xfc);
    pci_write_address(address);
    vally_u32 value;
    __asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"((vally_u16)PCI_CONFIG_DATA));
    return value;
}
static void pci_write(vally_u8 bus,vally_u8 device,vally_u8 function,vally_u8 offset,vally_u32 value) {
    vally_u32 address=0x80000000U|((vally_u32)bus<<16)|((vally_u32)device<<11)|
                      ((vally_u32)function<<8)|(offset&0xfc);
    pci_write_address(address);
    __asm__ volatile ("outl %0, %1" : : "a"(value), "Nd"((vally_u16)PCI_CONFIG_DATA));
}
static vally_u32 port_read32(vally_u16 port) {
    vally_u32 value;
    __asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
static void port_write32(vally_u16 port,vally_u32 value) {
    __asm__ volatile ("outl %0, %1" : : "a"(value), "Nd"(port));
}

/* This probes PCI function 1022:2000 and resets its I/O registers.
   DMA rings, interrupts and the Ethernet/IP protocols are not initialized. */
int pcnet_probe_reset(void) {
    adapter_port=0;
    for(vally_u32 device=0;device<32;++device) {
        vally_u32 id=pci_read(0,(vally_u8)device,0,0);
        if((id&0xffffU)!=PCNET_VENDOR||((id>>16)&0xffffU)!=PCNET_DEVICE)continue;
        vally_u32 header=pci_read(0,(vally_u8)device,0,0x0c);
        vally_u32 functions=((header>>16)&0x80U)?8:1;
        for(vally_u32 function=0;function<functions;++function) {
            id=pci_read(0,(vally_u8)device,(vally_u8)function,0);
            if((id&0xffffU)!=PCNET_VENDOR||((id>>16)&0xffffU)!=PCNET_DEVICE)continue;
            vally_u32 bar=pci_read(0,(vally_u8)device,(vally_u8)function,0x10);
            if(!(bar&1U))return 0;
            vally_u32 base=bar&~3U;
            if(!base||base>0xfffcU)return 0;
            vally_u32 command=pci_read(0,(vally_u8)device,(vally_u8)function,4);
            pci_write(0,(vally_u8)device,(vally_u8)function,4,command|1U);
            adapter_port=(vally_u16)base;
            (void)port_read32((vally_u16)(adapter_port+0x14));
            return 1;
        }
    }
    return 0;
}
vally_u16 pcnet_io_base(void) { return adapter_port; }
