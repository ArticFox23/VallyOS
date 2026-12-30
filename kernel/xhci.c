#include "xhci.h"
#define ADDRESS_MASK 0x000ffffffffff000ULL
static void out32(vally_u16 port,vally_u32 value){
    __asm__ volatile("outl %0,%1"::"a"(value),"Nd"(port));
}
static vally_u32 pci(unsigned b,unsigned d,unsigned f,unsigned reg){
    vally_u32 value;
    out32(0xcf8,0x80000000U|(b<<16)|(d<<11)|(f<<8)|(reg&252));
    __asm__ volatile("inl %1,%0":"=a"(value):"Nd"((vally_u16)0xcfc));return value;
}
static int mapped(vally_u64 address){
    vally_u64 cr3,cr4;__asm__ volatile("mov %%cr3,%0":"=r"(cr3));
    __asm__ volatile("mov %%cr4,%0":"=r"(cr4));
    if((cr4&(1ULL<<12))||address>=0x800000000000ULL)return 0;
    vally_u64 table=cr3&ADDRESS_MASK;
    for(int s=39;s>=12;s-=9){
        vally_u64 e=((volatile vally_u64 *)table)[(address>>s)&511];
        if((e&3)!=3)return 0;
        if((s==30||s==21)&&(e&128)){
            vally_u64 mask=(1ULL<<s)-1;
            return ((e&ADDRESS_MASK&~mask)|(address&mask))==address;
        }
        table=e&ADDRESS_MASK;
    }
    return table==(address&~4095ULL);
}
void xhci_probe(vally_xhci_info *info){
    if(!info)return;
    *info=(vally_xhci_info){0};
    for(unsigned b=0;b<256;++b)for(unsigned d=0;d<32;++d)for(unsigned f=0;f<8;++f){
        if(pci(b,d,f,0)==0xffffffffU){if(!f)break;continue;}
        if((pci(b,d,f,8)>>8)!=0x0c0330U)continue;
        ++info->controllers;
        vally_u32 bar=pci(b,d,f,0x10);
        if((bar&1)||!(pci(b,d,f,4)&2))continue;
        vally_u64 base=bar&~15U;
        if((bar&6)==4)base|=(vally_u64)pci(b,d,f,0x14)<<32;
        if(!base||!mapped(base)||!mapped(base+0x0f))continue;
        volatile vally_u32 *cap=(volatile vally_u32 *)base;
        unsigned length=cap[0]&255,ports=cap[1]>>24,slots=cap[1]&255;
        if(length<0x20||(length&3)||!ports)continue;
        ++info->mapped;info->ports+=ports;info->slots+=slots;
        for(unsigned p=0;p<ports;++p){
            vally_u64 at=base+length+0x400+(vally_u64)p*16;
            if(mapped(at)&&(*(volatile vally_u32 *)at&1))++info->connected;
        }
    }
}
