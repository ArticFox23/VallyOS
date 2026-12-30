#include "audio.h"
#include "hda.h"
#include "memory.h"
#include "fs.h"

/* Intel ICH AC'97, 48 kHz stereo signed PCM. DMA is limited to owned pages. */
#define AUDIO_BYTES 960000U
#define AUDIO_PAGES 236
#define AUDIO_CHUNK 96000U
#define PCI_ADDR 0xcf8
#define PCI_DATA 0xcfc
static vally_u16 codec,bm;
static int backend;
#define PCM_OFFSET 128U
static vally_u64 allocation;
static vally_u32 pcm_size,recorded_peak;
static int replay_recording,saved_preview;
static unsigned char preview[4096];
static int state;
static vally_u16 stream;
static vally_u8 in8(vally_u16 p){vally_u8 v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static vally_u16 in16(vally_u16 p){vally_u16 v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static vally_u32 in32(vally_u16 p){vally_u32 v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
static void out8(vally_u16 p,vally_u8 v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static void out16(vally_u16 p,vally_u16 v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p));}
static void out32(vally_u16 p,vally_u32 v){__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p));}
static vally_u32 pci_read(vally_u32 b,vally_u32 d,vally_u32 f,vally_u32 reg){
    out32(PCI_ADDR,0x80000000U|(b<<16)|(d<<11)|(f<<8)|(reg&0xfc));return in32(PCI_DATA);
}
static unsigned char *pcm(void){return (unsigned char *)(allocation+4096+PCM_OFFSET);}
static void copy_bytes(unsigned char *d,const unsigned char *s,vally_u32 n){while(n--)*d++=*s++;}
static void put16(unsigned char *p,vally_u16 v){p[0]=(unsigned char)v;p[1]=(unsigned char)(v>>8);}
static void put32(unsigned char *p,vally_u32 v){put16(p,(vally_u16)v);put16(p+2,(vally_u16)(v>>16));}
static vally_u32 get32(const unsigned char *p){return (vally_u32)p[0]|((vally_u32)p[1]<<8)|((vally_u32)p[2]<<16)|((vally_u32)p[3]<<24);}
static vally_u16 get16(const unsigned char *p){return (vally_u16)(p[0]|(p[1]<<8));}
static int tag(const unsigned char *p,const char *s){return p[0]==s[0]&&p[1]==s[1]&&p[2]==s[2]&&p[3]==s[3];}
int audio_init(void){
    if(backend)return 1;
    for(vally_u32 b=0;b<256;++b)for(vally_u32 d=0;d<32;++d)for(vally_u32 f=0;f<8;++f){
        vally_u32 id=pci_read(b,d,f,0);
        if(f==0&&id==0xffffffffU)break;
        if((pci_read(b,d,f,8)>>8)==0x040300U){
            vally_u32 bar=pci_read(b,d,f,0x10),cmd=pci_read(b,d,f,4);
            vally_u64 address=bar&~15U;
            if((bar&1)||!address)continue;
            if((bar&6)==4)address|=(vally_u64)pci_read(b,d,f,0x14)<<32;
            out32(PCI_ADDR,0x80000000U|(b<<16)|(d<<11)|(f<<8)|4);
            out16(PCI_DATA,(vally_u16)(cmd|6));
            if(hda_init(address)){backend=2;state=AUDIO_IDLE;return 1;}
            out32(PCI_ADDR,0x80000000U|(b<<16)|(d<<11)|(f<<8)|4);
            out16(PCI_DATA,(vally_u16)cmd);
            continue;
        }
        if(id!=0x24158086U)continue;
        vally_u32 a=pci_read(b,d,f,0x10),m=pci_read(b,d,f,0x14),cmd=pci_read(b,d,f,4);
        if(!(a&1)||!(m&1)||(a&~3U)>0xff00||(m&~3U)>0xff00)continue;
        out32(PCI_ADDR,0x80000000U|(b<<16)|(d<<11)|(f<<8)|4);
        out16(PCI_DATA,(vally_u16)(cmd|5));
        vally_u16 c=(vally_u16)(a&~3U),mixer=(vally_u16)(m&~3U);
        out32(mixer+0x2c,in32(mixer+0x2c)|2);
        vally_u32 timeout=1000000;
        while(timeout--&&!(in32(mixer+0x30)&0x100)){}
        if(!(in32(mixer+0x30)&0x100))continue;
        codec=c;bm=mixer;
        out16(codec+0x02,0x0808);out16(codec+0x18,0x0808);
        out16(codec+0x0e,0x0008);out16(codec+0x1a,0);out16(codec+0x1c,0x0808);
        backend=1;state=AUDIO_IDLE;return 1;
    }
    return 0;
}
int audio_state(void){return state;}
const char *audio_backend(void){return backend==2?"HD AUDIO":backend==1?"AC'97":"NONE";}
static int prepare(void){
    if(!backend)return 0;
    if(!allocation){
        allocation=memory_alloc_pages(AUDIO_PAGES);
        if(!allocation||allocation+4096ULL*AUDIO_PAGES>0x100000000ULL){
            if(allocation)memory_free_pages(allocation,AUDIO_PAGES);
            allocation=0;state=AUDIO_ERROR;return 0;
        }
    }
    return 1;
}
static int start(vally_u16 channel,vally_u32 size){
    if(!prepare()||!size||size>AUDIO_BYTES||(size&3))return 0;
    if(backend==2)return hda_start(channel==0,allocation,(vally_u64)pcm(),size);
    stream=channel;
    out8(bm+stream+0x0b,0);out8(bm+stream+0x0b,2);
    vally_u32 timeout=100000;
    while(timeout--&&(in8(bm+stream+0x0b)&2)){}
    if(in8(bm+stream+0x0b)&2){state=AUDIO_ERROR;return 0;}
    vally_u32 *bdl=(vally_u32 *)allocation;
    vally_u32 count=(size+AUDIO_CHUNK-1)/AUDIO_CHUNK;
    for(vally_u32 i=0;i<count;++i){
        vally_u32 offset=i*AUDIO_CHUNK,n=size-offset;if(n>AUDIO_CHUNK)n=AUDIO_CHUNK;
        bdl[i*2]=(vally_u32)(allocation+4096+PCM_OFFSET+offset);bdl[i*2+1]=n/2;
    }
    __asm__ volatile("":::"memory");
    out16(bm+stream+6,0x1c);out32(bm+stream,(vally_u32)allocation);
    out8(bm+stream+5,(vally_u8)(count-1));out8(bm+stream+0x0b,1);
    return 1;
}
int audio_record(void){
    if(state==AUDIO_PLAYING||state==AUDIO_RECORDING||!prepare())return 0;
    pcm_size=recorded_peak=0;replay_recording=saved_preview=0;
    /* Clear reused DMA pages before capture, including any unwritten tail. */
    for(vally_u32 i=0;i<AUDIO_BYTES;++i)pcm()[i]=0;
    if(!start(0,AUDIO_BYTES))return 0;
    state=AUDIO_RECORDING;return 1;
}
int audio_play(const char *dir,const char *name){
    if(state==AUDIO_PLAYING||state==AUDIO_RECORDING||!prepare())return 0;
    unsigned char hdr[44];
    if(fs_read_at(dir,name,0,(char *)hdr,44)!=44||!tag(hdr,"RIFF")||!tag(hdr+8,"WAVE")||
       !tag(hdr+12,"fmt ")||get32(hdr+16)!=16||get16(hdr+20)!=1||!tag(hdr+36,"data"))return 0;
    vally_u32 n=get32(hdr+40);
    if(!n)return 0;
    if(get16(hdr+22)==1&&get32(hdr+24)==8000&&get16(hdr+34)==8){
        if(n>sizeof(preview)||n>AUDIO_BYTES/24||fs_read_at(dir,name,44,(char *)preview,n)!=n)return 0;
        for(vally_u32 i=0;i<n;++i){
            vally_u16 sample=(vally_u16)((int)preview[i]-128)*256U;
            for(unsigned k=0;k<6;++k){put16(pcm()+(i*6+k)*4,sample);put16(pcm()+(i*6+k)*4+2,sample);}
        }
        n*=24;
    }else if(get16(hdr+22)!=2||get32(hdr+24)!=48000||get16(hdr+34)!=16||
             n>AUDIO_BYTES||(n&3)||fs_read_at(dir,name,44,(char *)pcm(),n)!=n)return 0;
    if(!start(0x10,n))return 0;
    replay_recording=0;pcm_size=0;state=AUDIO_PLAYING;return 1;
}
int audio_play_recording(void){
    if(state!=AUDIO_READY||!pcm_size||!start(0x10,pcm_size))return 0;
    replay_recording=1;state=AUDIO_PLAYING;return 1;
}
static void playback_finished(void){
    state=replay_recording?AUDIO_READY:AUDIO_IDLE;replay_recording=0;
}
static void finish_recording(vally_u32 size){
    pcm_size=size&~3U;
    if(!pcm_size||pcm_size>AUDIO_BYTES){state=AUDIO_IDLE;return;}
    recorded_peak=0;
    for(vally_u32 i=0;i+1<pcm_size;i+=2){
        int sample=(short)(pcm()[i]|(pcm()[i+1]<<8));
        unsigned magnitude=(unsigned)(sample<0?-sample:sample);
        if(magnitude>recorded_peak)recorded_peak=magnitude;
    }
    unsigned char *h=pcm()-44;
    copy_bytes(h,(const unsigned char *)"RIFF",4);put32(h+4,36+pcm_size);
    copy_bytes(h+8,(const unsigned char *)"WAVEfmt ",8);put32(h+16,16);
    put16(h+20,1);put16(h+22,2);put32(h+24,48000);put32(h+28,192000);
    put16(h+32,4);put16(h+34,16);copy_bytes(h+36,(const unsigned char *)"data",4);put32(h+40,pcm_size);
    state=AUDIO_READY;
}
void audio_poll(void){
    if(state!=AUDIO_PLAYING&&state!=AUDIO_RECORDING)return;
    if(backend==2){
        int done=hda_poll();if(!done)return;
        hda_stop();
        if(done<0){state=AUDIO_ERROR;return;}
        if(state==AUDIO_RECORDING)finish_recording(AUDIO_BYTES);else playback_finished();
        return;
    }
    vally_u16 status=in16(bm+stream+6);
    if(status&0x10){out8(bm+stream+0x0b,0);state=AUDIO_ERROR;return;}
    if(!(status&1))return;
    out8(bm+stream+0x0b,0);
    if(state==AUDIO_RECORDING)finish_recording(AUDIO_BYTES);else playback_finished();
}
void audio_stop(void){
    if(state==AUDIO_PLAYING||state==AUDIO_RECORDING){
        int recording=state==AUDIO_RECORDING;
        if(backend==2){
            vally_u32 position=hda_position();hda_stop();
            if(recording)finish_recording(position);else playback_finished();
            return;
        }
        vally_u32 index=in8(bm+stream+4),remaining=in16(bm+stream+8);
        out8(bm+stream+0x0b,0);
        if(recording){
            vally_u32 size=index<10&&remaining<=AUDIO_CHUNK/2?
                (index+1)*AUDIO_CHUNK-remaining*2:0;
            finish_recording(size);
        }else playback_finished();
    }
}
vally_u32 audio_recorded_peak(void){return recorded_peak;}
int audio_save(const char *dir,const char *name){
    saved_preview=0;
    if(state!=AUDIO_READY)return 0;
    if(pcm_size+44<=fs_max_file_size())
        return fs_write(dir,name,(const char *)(pcm()-44),pcm_size+44)==pcm_size+44;
    /* Legacy volumes have a 4 KiB file limit. Save a clearly marked, short
       8 kHz mono preview which the studio can also play. */
    vally_u32 n=pcm_size/24;
    if(n>sizeof(preview)-44)n=sizeof(preview)-44;
    if(!n)return 0;
    static unsigned char wav[4096];
    copy_bytes(wav,(const unsigned char *)"RIFF",4);put32(wav+4,n+36);
    copy_bytes(wav+8,(const unsigned char *)"WAVEfmt ",8);put32(wav+16,16);
    put16(wav+20,1);put16(wav+22,1);put32(wav+24,8000);put32(wav+28,8000);
    put16(wav+32,1);put16(wav+34,8);copy_bytes(wav+36,(const unsigned char *)"data",4);put32(wav+40,n);
    for(vally_u32 i=0;i<n;++i){
        vally_u32 p=i*24;
        int l=(short)(pcm()[p]|pcm()[p+1]<<8),r=(short)(pcm()[p+2]|pcm()[p+3]<<8);
        wav[44+i]=(unsigned char)(((l+r)/2+32768)>>8);
    }
    if(fs_write(dir,name,(const char *)wav,n+44)!=n+44)return 0;
    saved_preview=1;return 1;
}
int audio_saved_preview(void){return saved_preview;}

/* A short local tone lets the user distinguish output problems from WAV decoding. */
int audio_test_tone(void){
    if(state==AUDIO_PLAYING||state==AUDIO_RECORDING||!prepare())return 0;
    unsigned char *p=pcm();
    for(vally_u32 frame=0;frame<48000;++frame){
        unsigned phase=(frame*440U)%48000U;
        vally_u16 sample=(vally_u16)(phase<24000?2500:(unsigned short)-2500);
        put16(p+frame*4,sample);put16(p+frame*4+2,sample);
    }
    if(!start(0x10,192000))return 0;
    replay_recording=0;pcm_size=0;
    state=AUDIO_PLAYING;return 1;
}
vally_u32 audio_level(void){
    if(state!=AUDIO_RECORDING||!allocation)return 0;
    vally_u32 pos;
    if(backend==2)pos=hda_position();
    else{
        vally_u32 index=in8(bm+stream+4),remaining=in16(bm+stream+8);
        if(index>=10||remaining>AUDIO_CHUNK/2)return 0;
        pos=(index+1)*AUDIO_CHUNK-remaining*2;
    }
    if(pos>AUDIO_BYTES)pos=AUDIO_BYTES;
    vally_u32 peak=0,start_pos=pos>1024?pos-1024:0;
    for(vally_u32 i=start_pos&~1U;i+1<pos;i+=2){
        int sample=(short)(pcm()[i]|(pcm()[i+1]<<8));
        unsigned mag=(unsigned)(sample<0?-sample:sample);if(mag>peak)peak=mag;
    }
    return peak;
}
