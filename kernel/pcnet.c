#include "pcnet.h"

#define PCI_CONFIG_ADDRESS 0x0cf8
#define PCI_CONFIG_DATA    0x0cfc
#define PCNET_VENDOR       0x1022
#define PCNET_DEVICE       0x2000
#define PCNET_RING_SIZE    8
#define PCNET_RING_LOG2    3
#define PCNET_BUFFER_SIZE  1536
#define PCNET_MAX_FRAME    1514

#define PCNET_CSR0         0
#define PCNET_CSR1         1
#define PCNET_CSR2         2
#define PCNET_BCR20        20
#define CSR0_INIT          0x0001
#define CSR0_START         0x0002
#define CSR0_STOP          0x0004
#define CSR0_IDON          0x0100
#define CSR0_TINT           0x0200
#define CSR0_RINT           0x0400
#define DESC_OWN            0x80000000U
#define DESC_STP            0x02000000U
#define DESC_ENP            0x01000000U
#define DESC_ERR            0x40000000U
#define DESC_COUNT_ONES     0x0000f000U

typedef struct __attribute__((aligned(16))) {
    volatile vally_u32 address;
    volatile vally_u32 status;
    volatile vally_u32 message_count;
    volatile vally_u32 reserved;
} pcnet_descriptor;

typedef struct __attribute__((aligned(16))) {
    vally_u32 ring_mode;
    vally_u32 physical_address_low;
    vally_u32 physical_address_high;
    vally_u32 logical_filter_low;
    vally_u32 logical_filter_high;
    vally_u32 receive_ring;
    vally_u32 transmit_ring;
} pcnet_initialization_block;

static pcnet_descriptor receive_ring[PCNET_RING_SIZE] __attribute__((aligned(16)));
static pcnet_descriptor transmit_ring[PCNET_RING_SIZE] __attribute__((aligned(16)));
static vally_u8 receive_buffers[PCNET_RING_SIZE][PCNET_BUFFER_SIZE] __attribute__((aligned(16)));
static vally_u8 transmit_buffers[PCNET_RING_SIZE][PCNET_BUFFER_SIZE] __attribute__((aligned(16)));
static pcnet_initialization_block initialization_block __attribute__((aligned(16)));
static vally_u8 station_address[6];
static vally_u16 adapter_port;
static vally_u8 pci_device, pci_function;
static vally_u32 receive_index, transmit_index, initialized;
static vally_u32 transmit_busy_count,transmit_error_count;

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
static vally_u8 in8(vally_u16 port) {
    vally_u8 value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
static void out16(vally_u16 port,vally_u16 value) {
    __asm__ volatile ("outw %0, %1" : : "a"(value), "Nd"(port));
}
static vally_u16 in16(vally_u16 port) {
    vally_u16 value;
    __asm__ volatile ("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
static vally_u16 csr_read(vally_u16 index) {
    out16((vally_u16)(adapter_port+0x12),index);
    return in16((vally_u16)(adapter_port+0x10));
}
static void csr_write(vally_u16 index,vally_u16 value) {
    out16((vally_u16)(adapter_port+0x12),index);
    out16((vally_u16)(adapter_port+0x10),value);
}
static void bcr_write(vally_u16 index,vally_u16 value) {
    out16((vally_u16)(adapter_port+0x12),index);
    out16((vally_u16)(adapter_port+0x16),value);
}
static int find_adapter(void) {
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
            vally_u32 base=bar&~0x1fU;
            if(!base||base>0xffe0U)return 0;
            adapter_port=(vally_u16)base;pci_device=(vally_u8)device;pci_function=(vally_u8)function;
            vally_u32 command=pci_read(0,pci_device,pci_function,4);
            pci_write(0,pci_device,pci_function,4,(command&0xffffU)|1U);
            (void)in16((vally_u16)(adapter_port+0x14));
            return 1;
        }
    }
    return 0;
}
static int address32(const void *pointer,vally_u32 *address) {
    vally_u64 value=(vally_u64)pointer;
    if(!pointer||value>0xffffffffULL)return 0;
    *address=(vally_u32)value;
    return 1;
}
int pcnet_init(void) {
    initialized=0;adapter_port=0;receive_index=transmit_index=0;
    if(!find_adapter())return 0;
    vally_u32 init_address,rx_address,tx_address,last_rx_address,last_tx_address;
    if(!address32(&initialization_block,&init_address)||
       !address32(receive_ring,&rx_address)||!address32(transmit_ring,&tx_address)||
       !address32(&receive_buffers[PCNET_RING_SIZE-1][PCNET_BUFFER_SIZE-1],&last_rx_address)||
       !address32(&transmit_buffers[PCNET_RING_SIZE-1][PCNET_BUFFER_SIZE-1],&last_tx_address))return 0;

    for(vally_u32 i=0;i<6;++i)station_address[i]=in8((vally_u16)(adapter_port+i));
    initialization_block.ring_mode=(PCNET_RING_LOG2<<28)|(PCNET_RING_LOG2<<20);
    initialization_block.physical_address_low=(vally_u32)station_address[0]|
        ((vally_u32)station_address[1]<<8)|((vally_u32)station_address[2]<<16)|
        ((vally_u32)station_address[3]<<24);
    initialization_block.physical_address_high=(vally_u32)station_address[4]|
        ((vally_u32)station_address[5]<<8);
    initialization_block.logical_filter_low=initialization_block.logical_filter_high=0;
    initialization_block.receive_ring=rx_address;
    initialization_block.transmit_ring=tx_address;

    for(vally_u32 i=0;i<PCNET_RING_SIZE;++i) {
        vally_u32 receive_address,transmit_address;
        if(!address32(receive_buffers[i],&receive_address)||
           !address32(transmit_buffers[i],&transmit_address))return 0;
        receive_ring[i].address=receive_address;
        receive_ring[i].status=DESC_OWN|DESC_COUNT_ONES|((0U-PCNET_BUFFER_SIZE)&0x0fffU);
        receive_ring[i].message_count=receive_ring[i].reserved=0;
        transmit_ring[i].address=transmit_address;
        transmit_ring[i].status=0;transmit_ring[i].message_count=transmit_ring[i].reserved=0;
    }

    vally_u32 command=pci_read(0,pci_device,pci_function,4);
    pci_write(0,pci_device,pci_function,4,(command&0xffffU)|5U);
    (void)in16((vally_u16)(adapter_port+0x14));
    csr_write(PCNET_CSR0,CSR0_STOP);
    bcr_write(PCNET_BCR20,2);
    csr_write(PCNET_CSR1,(vally_u16)init_address);
    csr_write(PCNET_CSR2,(vally_u16)(init_address>>16));
    __asm__ volatile ("" : : : "memory");
    csr_write(PCNET_CSR0,CSR0_INIT);
    vally_u32 timeout=1000000;
    while(timeout--&&!(csr_read(PCNET_CSR0)&CSR0_IDON)){}
    if(!timeout){csr_write(PCNET_CSR0,CSR0_STOP);return 0;}
    csr_write(PCNET_CSR0,CSR0_IDON);
    csr_write(PCNET_CSR0,CSR0_START);
    initialized=1;
    return 1;
}
int pcnet_send(const void *frame,vally_u32 length) {
    if(!initialized||!frame||length<14||length>PCNET_MAX_FRAME)return 0;
    pcnet_descriptor *descriptor=&transmit_ring[transmit_index];
    for(vally_u32 spin=0;spin<100000U&&(descriptor->status&DESC_OWN);++spin)
        __asm__ volatile ("pause");
    if(descriptor->status&DESC_OWN){++transmit_busy_count;return 0;}
    if(descriptor->status&DESC_ERR)++transmit_error_count;
    vally_u8 *target=transmit_buffers[transmit_index];
    const vally_u8 *source=(const vally_u8 *)frame;
    for(vally_u32 i=0;i<length;++i)target[i]=source[i];
    descriptor->message_count=descriptor->reserved=0;
    descriptor->status=DESC_COUNT_ONES|((0U-length)&0x0fffU)|DESC_STP|DESC_ENP;
    __asm__ volatile ("" : : : "memory");
    descriptor->status|=DESC_OWN;
    csr_write(PCNET_CSR0,CSR0_TINT);
    transmit_index=(transmit_index+1)&(PCNET_RING_SIZE-1);
    return 1;
}
int pcnet_receive(void *frame,vally_u32 capacity,vally_u32 *length) {
    if(length)*length=0;
    if(!initialized||!frame||!capacity||!length)return -1;
    pcnet_descriptor *descriptor=&receive_ring[receive_index];
    if(descriptor->status&DESC_OWN)return 0;
    __asm__ volatile ("" : : : "memory");
    vally_u32 status=descriptor->status,count=descriptor->message_count&0x0fffU;
    int valid=!(status&DESC_ERR)&&(status&DESC_STP)&&(status&DESC_ENP)&&count>=4;
    vally_u32 payload=valid?count-4:0;
    if(valid&&payload<=capacity) {
        vally_u8 *destination=(vally_u8 *)frame,*source=receive_buffers[receive_index];
        for(vally_u32 i=0;i<payload;++i)destination[i]=source[i];
        *length=payload;
    } else if(valid) {
        valid=0;
    }
    descriptor->message_count=descriptor->reserved=0;
    descriptor->status=DESC_OWN|DESC_COUNT_ONES|((0U-PCNET_BUFFER_SIZE)&0x0fffU);
    __asm__ volatile ("" : : : "memory");
    receive_index=(receive_index+1)&(PCNET_RING_SIZE-1);
    csr_write(PCNET_CSR0,CSR0_RINT);
    return valid?1:-1;
}
const vally_u8 *pcnet_mac_address(void) { return station_address; }
vally_u32 pcnet_transmit_busy_count(void){return transmit_busy_count;}
vally_u32 pcnet_transmit_error_count(void){return transmit_error_count;}
