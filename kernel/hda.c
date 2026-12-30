#include "hda.h"
#include "memory.h"

/* Polled Intel HDA controller. CORB/RIRB and stream buffers use owned DMA pages. */
#define PHYS_MASK 0x000ffffffffff000ULL
#define LIMIT 1000000U
static volatile unsigned char *regs;
static vally_u64 rings;
static vally_u32 corb_n,rirb_n,wp,rp,inputs,outputs,codec_addr;
static int active_stream=-1,adc=-1,dac=-1;
#ifdef VALLY_AUDIO_SELFTEST
static void debug(const char *s){while(*s){unsigned char c=(unsigned char)*s++;__asm__ volatile("outb %0,%1"::"a"(c),"Nd"((vally_u16)0xe9));}}
#else
static void debug(const char *s){(void)s;}
#endif
static vally_u32 stream_bytes;
static vally_u8 r8(unsigned o){return *(volatile vally_u8 *)(regs+o);}
static vally_u16 r16(unsigned o){return *(volatile vally_u16 *)(regs+o);}
static vally_u32 r32(unsigned o){return *(volatile vally_u32 *)(regs+o);}
static void w8(unsigned o,vally_u8 v){*(volatile vally_u8 *)(regs+o)=v;}
static void w16(unsigned o,vally_u16 v){*(volatile vally_u16 *)(regs+o)=v;}
static void w32(unsigned o,vally_u32 v){*(volatile vally_u32 *)(regs+o)=v;}
static void barrier(void){__asm__ volatile("":::"memory");}
static int wait32(unsigned off,vally_u32 mask,vally_u32 value){
    for(vally_u32 n=0;n<LIMIT;++n)if((r32(off)&mask)==value)return 1;
    return 0;
}
/* Firmware supplies identity mappings. Refuse an unmapped BAR before touching it. */
static int mapped(vally_u64 address){
    vally_u64 cr3,cr4;__asm__ volatile("mov %%cr3,%0":"=r"(cr3));
    __asm__ volatile("mov %%cr4,%0":"=r"(cr4));
    if((cr4&(1ULL<<12))||address>=0x800000000000ULL)return 0;
    vally_u64 table=cr3&PHYS_MASK;
    for(int shift=39;shift>=12;shift-=9){
        vally_u64 e=((volatile vally_u64 *)table)[(address>>shift)&511];
        if((e&3)!=3)return 0;
        if((shift==30||shift==21)&&(e&128)){
            vally_u64 mask=(1ULL<<shift)-1;
            return ((e&PHYS_MASK&~mask)|(address&mask))==address;
        }
        table=e&PHYS_MASK;
    }
    return table==(address&~4095ULL);
}
static int ring_size(vally_u8 caps){
    if(caps&0x40)return 256;if(caps&0x20)return 16;if(caps&0x10)return 2;return 0;
}
static vally_u8 ring_code(vally_u32 n){return n==256?2:n==16?1:0;}
static int command(vally_u32 verb,vally_u32 *response){
    if(!rings)return 0;
    vally_u32 next=(wp+1)%corb_n;
    ((volatile vally_u32 *)rings)[next]=((vally_u32)codec_addr<<28)|verb;
    barrier();wp=next;w16(0x48,(vally_u16)wp);
    for(vally_u32 n=0;n<LIMIT;++n){
        vally_u32 pos=r16(0x58)&255;
        if(pos!=rp){
            rp=(rp+1)%rirb_n;
            volatile vally_u32 *entry=(volatile vally_u32 *)(rings+1024+rp*8);
            barrier();vally_u32 value=entry[0],ext=entry[1];
            w8(0x5d,1);
            if((ext&15)!=codec_addr||(ext&16)){debug("HDA_RESPONSE_FAIL ");return 0;}
            if(response)*response=value;return 1;
        }
    }
    debug("HDA_COMMAND_TIMEOUT ");return 0;
}
static int verb8(int node,unsigned verb,unsigned value,vally_u32 *response){
    return command(((vally_u32)node<<20)|((vally_u32)verb<<8)|(value&255),response);
}
static int verb16(int node,unsigned verb,unsigned value){
    return command(((vally_u32)node<<20)|((vally_u32)verb<<16)|(value&65535),0);
}
static int param(int node,unsigned id,vally_u32 *out){return verb8(node,0xf00,id,out);}
typedef struct {vally_u32 caps,pincaps,config,sense;int count,links[32];} widget;
static widget nodes[128];
static int first_node,last_node;
static int load_links(int n){
    vally_u32 len;
    if(!(nodes[n].caps&(1U<<8)))return 1;
    if(!param(n,0x0e,&len))return 0;
    int count=len&127,wide=!!(len&128),step=wide?2:4,used=0,previous=-1;
    for(int i=0;i<count;i+=step){
        vally_u32 packed;if(!verb8(n,0xf02,(unsigned)i,&packed))return 0;
        for(int j=0;j<step&&i+j<count;++j){
            unsigned bits=wide?16:8,raw=(packed>>(j*bits))&(wide?65535U:255U);
            int range=!!(raw&(wide?0x8000:0x80)),end=(int)(raw&(wide?0x7fff:0x7f));
            int begin=range&&previous>=0?previous+1:end;
            if(end>=128||begin>end)return 0;
            for(int k=begin;k<=end;++k){if(used>=32)return 0;nodes[n].links[used++]=k;}
            previous=end;
        }
    }
    nodes[n].count=used;return 1;
}
static int route(int from,int type,int *path,int *indices,int depth,unsigned char *seen){
    if(from<first_node||from>=last_node||depth>=32||seen[from])return 0;
    seen[from]=1;path[depth]=from;
    if(type==20||type==21){
        /* Prefer a connected microphone pin over line-in or an unused jack. */
        widget *w=&nodes[from];
        if(((w->caps>>20)&15)==4&&(w->pincaps&0x20)&&
           ((w->config>>20)&15)==10&&((w->config>>30)&3)!=1&&
           (type==20||(w->sense&0x80000000U)))return depth+1;
    }else if(((nodes[from].caps>>20)&15)==(unsigned)type){
        if(type!=4||((nodes[from].pincaps&0x20)&&((nodes[from].config>>30)&3)!=1))return depth+1;
    }
    for(int i=0;i<nodes[from].count;++i){
        indices[depth]=i;int result=route(nodes[from].links[i],type,path,indices,depth+1,seen);
        if(result)return result;
    }
    return 0;
}
static int configure_path(int *path,int *indices,int count,int input){
    for(int i=0;i<count;++i){
        int n=path[i];widget *w=&nodes[n];unsigned type=(w->caps>>20)&15;
        if((w->caps&(1U<<10))&&!verb8(n,0x705,0,0))return 0;
        if(i+1<count&&w->count>1&&type!=2&&!verb8(n,0x701,(unsigned)indices[i],0))return 0;
        if(w->caps&4){
            vally_u32 amp=0;param(n,0x12,&amp);
            if(!verb16(n,3,0xb000|(amp&127)))return 0;
        }
        if((w->caps&2)&&i+1<count){
            vally_u32 amp=0;param(n,0x0d,&amp);
            if(!verb16(n,3,0x7000|((unsigned)indices[i]<<8)|(amp&127)))return 0;
        }
        if(type==4){
            unsigned ctl=input?0x20:0x40;
            if(input){
                /* VRef capability bits 12, 9 and 8 correspond to 80%, 50%, ground. */
                if(w->pincaps&(1U<<12))ctl|=4;
                else if(w->pincaps&(1U<<9))ctl|=1;
            }
            if(!verb8(n,0x707,ctl,0))return 0;
            if(!input&&(w->pincaps&(1U<<16))&&!verb8(n,0x70c,2,0))return 0;
        }
    }
    return 1;
}
static int discover(void){
    vally_u32 root;if(!param(0,4,&root)){debug("HDA_ROOT_FAIL ");return 0;}
    int start=(root>>16)&255,count=root&255,afg=-1;
    for(int n=start;n<start+count&&n<128;++n){
        vally_u32 type;if(!param(n,5,&type)){debug("HDA_AFG_QUERY_FAIL ");return 0;}
        if((type&255)==1){afg=n;break;}
    }
    if(afg<0||!verb8(afg,0x705,0,0)||!param(afg,4,&root)){debug("HDA_AFG_FAIL ");return 0;}
    first_node=(root>>16)&255;last_node=first_node+(root&255);
    if(first_node<1||last_node>128||last_node<=first_node){debug("HDA_NODES_FAIL ");return 0;}
    for(int n=first_node;n<last_node;++n){
        widget *w=&nodes[n];w->count=0;w->pincaps=w->config=w->sense=0;
        if(!param(n,9,&w->caps)||!load_links(n)){debug("HDA_WIDGET_FAIL ");return 0;}
        if(((w->caps>>20)&15)==4){
            if(!param(n,0x0c,&w->pincaps)||!verb8(n,0xf1c,0,&w->config)){debug("HDA_PIN_FAIL ");return 0;}
            if(w->pincaps&4U)(void)verb8(n,0xf09,0,&w->sense);
        }
    }
    int path[32],indices[32];unsigned char seen[128];
    /* Prefer analog speakers and headphones, then other output pins. */
    for(int pass=0;pass<2&&dac<0;++pass)for(int n=first_node;n<last_node;++n){
        widget *w=&nodes[n];if(((w->caps>>20)&15)!=4||!(w->pincaps&0x10))continue;
        unsigned device=(w->config>>20)&15;if(pass==0&&device>1)continue;
        for(int k=0;k<128;++k)seen[k]=0;
        int len=route(n,0,path,indices,0,seen);
        if(len&&configure_path(path,indices,len,0)){dac=path[len-1];break;}
    }
    for(int pass=0;pass<3&&adc<0;++pass)for(int n=first_node;n<last_node&&adc<0;++n){
        if(((nodes[n].caps>>20)&15)!=1)continue;
        for(int k=0;k<128;++k)seen[k]=0;
        int len=route(n,pass==0?21:pass==1?20:4,path,indices,0,seen);
        if(len&&configure_path(path,indices,len,1))adc=n;
    }
    if(dac<0&&adc<0)debug("HDA_NO_ROUTE ");return dac>=0||adc>=0;
}
int hda_init(vally_u64 mmio){
    if(!mmio||(mmio&0x3fff)||!mapped(mmio)||!mapped(mmio+0x3fff)){debug("HDA_BAR_UNMAPPED");return 0;}
    debug("HDA_BAR_OK");
    regs=(volatile unsigned char *)mmio;
    w32(8,r32(8)&~1U);if(!wait32(8,1,0))goto fail;
    w32(8,r32(8)|1);if(!wait32(8,1,1))goto fail;
    vally_u16 present=0;
    for(vally_u32 n=0;n<LIMIT&&!present;++n)present=r16(0x0e)&0x7fff;
    if(!present)goto fail;
    codec_addr=0;while(!(present&(1U<<codec_addr)))++codec_addr;
    vally_u16 cap=r16(0);inputs=(cap>>8)&15;outputs=(cap>>12)&15;
    corb_n=ring_size(r8(0x4e));rirb_n=ring_size(r8(0x5e));
    if(!corb_n||!rirb_n||(!inputs&&!outputs))goto fail;
    rings=memory_alloc_page();if(!rings)goto fail;
    for(unsigned i=0;i<4096;++i)((volatile unsigned char *)rings)[i]=0;
    w8(0x4c,0);w8(0x5c,0);
    w8(0x4e,ring_code(corb_n));w8(0x5e,ring_code(rirb_n));
    w32(0x40,(vally_u32)rings);w32(0x44,(vally_u32)(rings>>32));
    w32(0x50,(vally_u32)(rings+1024));w32(0x54,(vally_u32)((rings+1024)>>32));
    w16(0x4a,0x8000);w16(0x4a,0);w16(0x48,0);w16(0x58,0x8000);
    w16(0x5a,1);w8(0x5d,5);w8(0x4d,1);w8(0x5c,3);w8(0x4c,2);
    wp=rp=0;
    if(!discover()){debug("HDA_CODEC_FAILED");goto fail;}
    debug("HDA_READY");return 1;
fail:
    if(rings){w8(0x4c,0);w8(0x5c,0);memory_free_page(rings);rings=0;}
    regs=0;adc=dac=-1;return 0;
}
int hda_start(int input,vally_u64 page,vally_u64 buffer,vally_u32 bytes){
    if(!regs||active_stream>=0||!bytes||(bytes&3)||(input?(adc<0||!inputs):(dac<0||!outputs)))return 0;
    unsigned index=input?0:inputs,base=0x80+index*0x20,tag=input?1:2;
    w32(base,r32(base)&0x00fffffcU);w32(base,(r32(base)&0xffffffU)|1);
    if(!wait32(base,1,1))return 0;
    w32(base,(r32(base)&0xffffffU)&~1U);if(!wait32(base,1,0))return 0;
    volatile vally_u32 *bdl=(volatile vally_u32 *)(page+3072);
    bdl[0]=(vally_u32)buffer;bdl[1]=(vally_u32)(buffer>>32);bdl[2]=bytes;bdl[3]=1;
    barrier();
    w8(base+3,0x1c);w32(base+8,bytes);w16(base+0x0c,0);w16(base+0x12,0x11);
    w32(base+0x18,(vally_u32)(page+3072));w32(base+0x1c,(vally_u32)((page+3072)>>32));
    int converter=input?adc:dac;
    if(!verb16(converter,2,0x11)||!verb8(converter,0x706,tag<<4,0))return 0;
    w32(base,(tag<<20)|2);active_stream=(int)base;stream_bytes=bytes;return 1;
}
int hda_poll(void){
    if(active_stream<0)return -1;
    vally_u8 status=r8((unsigned)active_stream+3);
    if(status&0x18)return -1;
    return !!(status&4);
}
vally_u32 hda_position(void){
    if(active_stream<0)return 0;
    vally_u32 p=r32((unsigned)active_stream+4);return p>stream_bytes?stream_bytes:p;
}
void hda_stop(void){
    if(active_stream<0)return;
    unsigned base=(unsigned)active_stream;
    w32(base,(r32(base)&0xffffffU)&~2U);w8(base+3,0x1c);active_stream=-1;
}
