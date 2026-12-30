#include "usb_ohci.h"
#include "memory.h"
#include "interrupts.h"

#define MASK 0x000ffffffffff000ULL
#define LIMIT 15
static volatile vally_u32 *regs;
static vally_u64 page;
static vally_usb_device devices[LIMIT];
static vally_u32 count;
static vally_u8 low_speed[LIMIT+1],default_low;

static void out32(vally_u16 port,vally_u32 value){
    __asm__ volatile("outl %0,%1"::"a"(value),"Nd"(port));
}
static vally_u32 in32(vally_u16 port){
    vally_u32 value;__asm__ volatile("inl %1,%0":"=a"(value):"Nd"(port));return value;
}
static vally_u32 pci(unsigned b,unsigned d,unsigned f,unsigned r){
    out32(0xcf8,0x80000000U|(b<<16)|(d<<11)|(f<<8)|(r&252));return in32(0xcfc);
}
vally_u32 usb_host_types(void){
    vally_u32 types=0;
    for(unsigned b=0;b<256;++b)for(unsigned d=0;d<32;++d)for(unsigned f=0;f<8;++f){
        if(pci(b,d,f,0)==0xffffffffU){if(!f)break;continue;}
        vally_u32 class_code=pci(b,d,f,8)>>8;
        if(class_code==0x0c0300U)types|=USB_HOST_UHCI;
        if(class_code==0x0c0310U)types|=USB_HOST_OHCI;
        if(class_code==0x0c0320U)types|=USB_HOST_EHCI;
        if(class_code==0x0c0330U)types|=USB_HOST_XHCI;
    }
    return types;
}
static int identity(vally_u64 a){
    vally_u64 cr3,cr4;__asm__ volatile("mov %%cr3,%0":"=r"(cr3));
    __asm__ volatile("mov %%cr4,%0":"=r"(cr4));
    if((cr4&(1ULL<<12))||a>=0x800000000000ULL)return 0;
    vally_u64 table=cr3&MASK;
    for(int s=39;s>=12;s-=9){
        vally_u64 e=((volatile vally_u64 *)table)[(a>>s)&511];
        if((e&3)!=3)return 0;
        if((s==30||s==21)&&(e&128)){
            vally_u64 m=(1ULL<<s)-1;return ((e&MASK&~m)|(a&m))==a;
        }
        table=e&MASK;
    }
    return table==(a&~4095ULL);
}
static int wait_bits(unsigned reg,vally_u32 mask,vally_u32 value,vally_u32 ms){
    vally_u64 start=timer_milliseconds();
    do {if((regs[reg/4]&mask)==value)return 1;}while(timer_milliseconds()-start<ms);
    return 0;
}
static void delay(vally_u32 ms){
    vally_u64 start=timer_milliseconds();while(timer_milliseconds()-start<ms){}
}
static int attach(void){
    if(regs)return 1;
    for(unsigned b=0;b<256;++b)for(unsigned d=0;d<32;++d)for(unsigned f=0;f<8;++f){
        vally_u32 id=pci(b,d,f,0);if(!f&&id==0xffffffffU)break;
        if((pci(b,d,f,8)>>8)!=0x0c0310U)continue;
        vally_u32 bar=pci(b,d,f,0x10),cmd=pci(b,d,f,4);
        vally_u64 addr=bar&~15U;
        if((bar&1)||!addr||!identity(addr)||!identity(addr+0xff))continue;
        out32(0xcf8,0x80000000U|(b<<16)|(d<<11)|(f<<8)|4);
        __asm__ volatile("outw %0,%1"::"a"((vally_u16)(cmd|6)),"Nd"((vally_u16)0xcfc));
        regs=(volatile vally_u32 *)addr;
        if(regs[0]!=0x10U)goto fail;
        if(regs[1]&(1U<<8)){
            regs[2]=8;if(!wait_bits(4,1U<<8,0,500))goto fail;
        }
        regs[1]=0;regs[2]=1;if(!wait_bits(8,1,0,500))goto fail;
        page=memory_alloc_page();
        if(!page||page>=0x100000000ULL)goto fail;
        for(unsigned i=0;i<4096;++i)((volatile vally_u8 *)page)[i]=0;
        regs[6]=(vally_u32)page; /* HCCA */
        vally_u32 fi=regs[13]&0x3fffU;if(!fi)fi=11999;
        regs[13]=(regs[13]&(1U<<31))|fi|(((fi-210)*6/7)<<16);
        regs[16]=fi*9/10;regs[5]=0xffffffffU;regs[3]=0xffffffffU;
        regs[1]=0x80;delay(20);return 1;
fail:
        regs[1]=0;
        if(page){memory_free_page(page);page=0;}
        regs=0;
        out32(0xcf8,0x80000000U|(b<<16)|(d<<11)|(f<<8)|4);
        __asm__ volatile("outw %0,%1"::"a"((vally_u16)cmd),"Nd"((vally_u16)0xcfc));
    }
    return 0;
}
typedef struct {volatile vally_u32 control,tail,head,next;} ohci_ed;
typedef struct {volatile vally_u32 control,begin,next,end;} ohci_td;
static void td(ohci_td *t,vally_u32 flags,vally_u32 begin,vally_u32 end,vally_u32 next){
    t->control=0xf0000000U|flags|(7U<<21);t->begin=begin;t->end=end;t->next=next;
}
int usb_ohci_control(vally_u8 address,vally_u8 mps,const vally_u8 setup[8],void *data,vally_u32 n){
    if(!regs||!page||address>LIMIT||(mps!=8&&mps!=16&&mps!=32&&mps!=64)||!setup||n>512||(!data&&n))return 0;
    volatile vally_u8 *mem=(volatile vally_u8 *)page;
    ohci_ed *ed=(ohci_ed *)(page+256);
    ohci_td *t=(ohci_td *)(page+288);
    vally_u32 base=(vally_u32)page,first=base+288,tail=base+336,buf=base+512;
    for(unsigned i=256;i<1024;++i)mem[i]=0;
    for(unsigned i=0;i<8;++i)mem[384+i]=setup[i];
    int input=!!(setup[0]&0x80);
    if(!input)for(unsigned i=0;i<n;++i)mem[512+i]=((const vally_u8 *)data)[i];
    td(&t[0],2U<<24,base+384,base+391,n?first+16:first+32);
    if(n)td(&t[1],(3U<<24)|((input?2U:1U)<<19),buf,buf+n-1,first+32);
    td(&t[2],(3U<<24)|((input&&n?1U:2U)<<19),0,0,tail);
    ed->control=address|((vally_u32)mps<<16)|((address?low_speed[address]:default_low)?1U<<13:0);
    ed->head=first;ed->tail=tail;ed->next=0;
    __asm__ volatile("":::"memory");
    regs[1]&=~0x10U;regs[8]=base+256;regs[2]=2;regs[1]|=0x10;
    vally_u64 start=timer_milliseconds();int ok=0;
    do{
        if(((t[2].control>>28)&15)==0){ok=1;break;}
        if(((t[0].control>>28)&15)<15&&((t[0].control>>28)&15)!=0)break;
        if(n&&((t[1].control>>28)&15)<15&&((t[1].control>>28)&15)!=0)break;
    }while(timer_milliseconds()-start<500);
    regs[1]&=~0x10U;
    /* Wait for the next frame before reusing descriptors. */
    delay(3);regs[9]=0;regs[8]=0;
    *(volatile vally_u32 *)(page+0x84)=0;regs[3]=2;
    if(ok&&input)for(unsigned i=0;i<n;++i)((vally_u8 *)data)[i]=mem[512+i];
    return ok;
}
static int request(unsigned addr,unsigned mps,unsigned type,unsigned req,unsigned value,
                   unsigned index,void *data,unsigned len){
    vally_u8 s[8]={(vally_u8)type,(vally_u8)req,(vally_u8)value,(vally_u8)(value>>8),
        (vally_u8)index,(vally_u8)(index>>8),(vally_u8)len,(vally_u8)(len>>8)};
    return usb_ohci_control((vally_u8)addr,(vally_u8)mps,s,data,len);
}
int usb_ohci_scan(void){
    count=0;if(!attach())return 0;
    unsigned ports=regs[18]&255;if(ports>LIMIT)ports=LIMIT;
    /* Disable existing ports before assigning addresses again. */
    for(unsigned port=0;port<ports;++port)regs[21+port]=1;
    for(unsigned port=0;port<ports;++port){
        unsigned r=21+port;
        regs[r]=1U<<8;delay(20);
        if(!(regs[r]&1))continue;
        regs[r]=1U<<4;
        if(!wait_bits(r,1U<<4,0,200)||!(regs[r]&2))continue;
        default_low=!!(regs[r]&(1U<<9));
        regs[r]=(1U<<20)|(1U<<16);
        vally_u8 desc[18]={0},cfg[9]={0},raw[512]={0};
        unsigned addr=count+1,mps=8;
        if(!request(0,8,0x80,6,0x100,0,desc,8)||desc[1]!=1||
           (desc[7]!=8&&desc[7]!=16&&desc[7]!=32&&desc[7]!=64))goto disable;
        mps=desc[7];
        if(!request(0,mps,0,5,addr,0,0,0))goto disable;
        delay(3);
        low_speed[addr]=default_low;
        if(!request(addr,mps,0x80,6,0x100,0,desc,18))goto disable;
        vally_usb_device *v=&devices[count];
        v->vendor=desc[8]|(desc[9]<<8);v->product=desc[10]|(desc[11]<<8);
        v->address=(vally_u8)addr;v->port=(vally_u8)(port+1);v->device_class=desc[4];
        v->interface_class=0;v->configuration=0;
        v->video=(vally_uvc_info){0};
        if(request(addr,mps,0x80,6,0x200,0,cfg,9)&&cfg[1]==2){
            unsigned len=cfg[2]|(cfg[3]<<8);v->configuration=cfg[5];
            if(len>=9&&len<=sizeof(raw)&&request(addr,mps,0x80,6,0x200,0,raw,len)){
                (void)usb_uvc_inspect(raw,len,&v->video);
                for(unsigned p=0;p+2<=len;){
                    unsigned size=raw[p];if(size<2||size>len-p)break;
                    if(raw[p+1]==4&&size>=9){
                        if(!v->interface_class||raw[p+5]==0x0e)v->interface_class=raw[p+5];
                    }
                    p+=size;
                }
            }
        }
        low_speed[addr]=default_low;++count;continue;
disable:
        regs[r]=1; /* Clear port enable after a failed enumeration. */
    }
    return 1;
}
vally_u32 usb_ohci_count(void){return count;}
int usb_ohci_device(vally_u32 i,vally_usb_device *out){
    if(i>=count||!out)return 0;*out=devices[i];return 1;
}
