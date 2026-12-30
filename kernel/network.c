#include "network.h"
#include "web_worker.h"
#include "pcnet.h"
#include "interrupts.h"
#include "fs.h"

#define ETH_IPV4 0x0800
#define ETH_ARP 0x0806
#define DHCP_XID 0x56414c59U
#define NET_FRAME_CAP 1600
#define DHCP_PAYLOAD 300

static vally_ipv4_config net_config;
static vally_u32 dhcp_ready;
static vally_u8 packet[NET_FRAME_CAP];

static vally_u16 read16(const vally_u8 *p){return (vally_u16)(((vally_u16)p[0]<<8)|p[1]);}
static vally_u32 read32(const vally_u8 *p){return ((vally_u32)p[0]<<24)|((vally_u32)p[1]<<16)|((vally_u32)p[2]<<8)|p[3];}
static void put16(vally_u8 *p,vally_u16 v){p[0]=(vally_u8)(v>>8);p[1]=(vally_u8)v;}
static void put32(vally_u8 *p,vally_u32 v){p[0]=(vally_u8)(v>>24);p[1]=(vally_u8)(v>>16);p[2]=(vally_u8)(v>>8);p[3]=(vally_u8)v;}
static void fill(vally_u8 *p,vally_u8 v,vally_u32 n){for(vally_u32 i=0;i<n;++i)p[i]=v;}
static void copy(vally_u8 *d,const vally_u8 *s,vally_u32 n){for(vally_u32 i=0;i<n;++i)d[i]=s[i];}
static vally_u16 checksum(const vally_u8 *p,vally_u32 n){
    vally_u32 sum=0;
    for(vally_u32 i=0;i+1<n;i+=2)sum+=((vally_u32)p[i]<<8)|p[i+1];
    if(n&1)sum+=(vally_u32)p[n-1]<<8;
    while(sum>>16)sum=(sum&0xffffU)+(sum>>16);
    return (vally_u16)~sum;
}
static vally_u32 ipv4_header(vally_u8 *ip,vally_u32 source,vally_u32 dest,vally_u16 payload,vally_u8 protocol){
    fill(ip,0,20);ip[0]=0x45;put16(ip+2,(vally_u16)(20+payload));ip[8]=64;ip[9]=protocol;
    put32(ip+12,source);put32(ip+16,dest);put16(ip+10,checksum(ip,20));return 20;
}
static int send_dhcp(vally_u8 type,vally_u32 requested,vally_u32 server){
    vally_u8 *mac=(vally_u8 *)pcnet_mac_address();
    fill(packet,0xff,6);copy(packet+6,mac,6);put16(packet+12,ETH_IPV4);
    vally_u8 *ip=packet+14;ipv4_header(ip,0,0xffffffffU,8+DHCP_PAYLOAD,17);
    vally_u8 *udp=ip+20;put16(udp,68);put16(udp+2,67);put16(udp+4,8+DHCP_PAYLOAD);put16(udp+6,0);
    vally_u8 *d=udp+8;fill(d,0,DHCP_PAYLOAD);d[0]=1;d[1]=1;d[2]=6;put32(d+4,DHCP_XID);d[10]=0x80;copy(d+28,mac,6);
    d[236]=99;d[237]=130;d[238]=83;d[239]=99;
    vally_u32 n=240;d[n++]=53;d[n++]=1;d[n++]=type;d[n++]=61;d[n++]=7;d[n++]=1;copy(d+n,mac,6);n+=6;
    if(type==3){d[n++]=50;d[n++]=4;put32(d+n,requested);n+=4;d[n++]=54;d[n++]=4;put32(d+n,server);n+=4;}
    d[n++]=55;d[n++]=4;d[n++]=1;d[n++]=3;d[n++]=6;d[n++]=15;d[n++]=255;
    return pcnet_send(packet,14+20+8+DHCP_PAYLOAD);
}
static int parse_dhcp(const vally_u8 *f,vally_u32 length,vally_u8 *message,vally_ipv4_config *cfg,vally_u32 *server){
    if(length<14+20+8+240||read16(f+12)!=ETH_IPV4)return 0;
    const vally_u8 *ip=f+14;vally_u32 ihl=(ip[0]&15U)*4U;
    if((ip[0]>>4)!=4||ihl<20||length<14+ihl+8+240||ip[9]!=17)return 0;
    const vally_u8 *udp=ip+ihl;vally_u32 udp_length=read16(udp+4);
    if(read16(udp)!=67||read16(udp+2)!=68||udp_length<8+240||14+ihl+udp_length>length)return 0;
    const vally_u8 *d=udp+8;if(d[0]!=2||read32(d+4)!=DHCP_XID||d[236]!=99||d[237]!=130||d[238]!=83||d[239]!=99)return 0;
    *message=0;cfg->address=read32(d+16);*server=read32(d+20);
    vally_u32 pos=240,limit=udp_length-8;
    while(pos<limit){vally_u8 tag=d[pos++];if(tag==255)break;if(tag==0)continue;if(pos>=limit)break;
        vally_u8 n=d[pos++];if(pos+n>limit)break;
        if(tag==53&&n==1)*message=d[pos];
        else if(tag==54&&n==4)*server=read32(d+pos);
        else if(tag==1&&n==4)cfg->netmask=read32(d+pos);
        else if(tag==3&&n>=4)cfg->gateway=read32(d+pos);
        else if(tag==6&&n>=4)cfg->dns=read32(d+pos);
        pos+=n;
    }
    return *message!=0;
}
int network_dhcp_configure(vally_u32 timeout_ms){
    dhcp_ready=0;fill((vally_u8 *)&net_config,0,sizeof(net_config));
    if(!pcnet_mac_address())return 0;
    vally_u64 start=timer_milliseconds();vally_u32 offered=0,server=0,requested=0;
    send_dhcp(1,0,0);
    while(timer_milliseconds()-start<timeout_ms){
        vally_u32 length=0;int got=pcnet_receive(packet,sizeof(packet),&length);
        if(got>0){vally_u8 type=0;vally_ipv4_config candidate={0};vally_u32 candidate_server=0;
            if(parse_dhcp(packet,length,&type,&candidate,&candidate_server)){
                if(type==2&&!offered){offered=1;server=candidate_server;requested=candidate.address;send_dhcp(3,requested,server);}
                else if(type==5&&offered&&candidate.address){net_config=candidate;dhcp_ready=1;return 1;}
                else if(type==6)return 0;
            }
        }
        __asm__ volatile("pause");
    }
    return 0;
}
int network_get_ipv4_config(vally_ipv4_config *config){if(!config||!dhcp_ready)return 0;*config=net_config;return 1;}
static int resolve_gateway_mac(vally_u32 target,vally_u8 *out){
    vally_u8 *mac=(vally_u8 *)pcnet_mac_address();
    fill(packet,0xff,6);copy(packet+6,mac,6);put16(packet+12,ETH_ARP);
    vally_u8 *a=packet+14;fill(a,0,28);put16(a,1);put16(a+2,ETH_IPV4);a[4]=6;a[5]=4;put16(a+6,1);
    copy(a+8,mac,6);put32(a+14,net_config.address);put32(a+24,target);
    fill(packet+42,0,18);
    if(!pcnet_send(packet,60))return 0;
    vally_u64 until=timer_milliseconds()+700;
    while(timer_milliseconds()<until){
        if(web_worker_checkpoint())return 0;
        vally_u32 len=0;if(pcnet_receive(packet,sizeof(packet),&len)>0&&len>=42&&read16(packet+12)==ETH_ARP){
            const vally_u8 *r=packet+14;if(read16(r+6)==2&&read32(r+14)==target){copy(out,r+8,6);return 1;}
        }
    }
    return 0;
}
static int skip_dns_name(const vally_u8 *p,vally_u32 len,vally_u32 *offset){
    vally_u32 i=*offset,steps=0;
    while(i<len&&steps++<128){vally_u8 n=p[i++];if(!n){*offset=i;return 1;}if((n&0xc0)==0xc0){if(i>=len)return 0;*offset=i+1;return 1;}if(n&0xc0||i+n>len)return 0;i+=n;}
    return 0;
}
int network_ping(vally_u32 target,vally_u32 *elapsed_ms){
    if(web_worker_busy()&&!web_worker_owns_network())return 0;
    if(elapsed_ms)*elapsed_ms=0;
    if(!dhcp_ready||!target||target==0xffffffffU||!elapsed_ms)return 0;
    if(target==net_config.address)return 1;
    vally_u32 next_hop=((target&net_config.netmask)==(net_config.address&net_config.netmask))?target:net_config.gateway;
    vally_u8 destination_mac[6];
    if(!next_hop||!resolve_gateway_mac(next_hop,destination_mac))return 0;
    vally_u8 *mac=(vally_u8 *)pcnet_mac_address();
    copy(packet,destination_mac,6);copy(packet+6,mac,6);put16(packet+12,ETH_IPV4);
    vally_u8 *ip=packet+14;ipv4_header(ip,net_config.address,target,24,1);
    vally_u8 *icmp=ip+20;fill(icmp,0,24);icmp[0]=8;put16(icmp+4,0x5641);put16(icmp+6,1);
    static const char payload[]="VALLY-PING";
    for(vally_u32 i=0;i<sizeof(payload)-1;++i)icmp[8+i]=(vally_u8)payload[i];
    put16(icmp+2,checksum(icmp,24));
    packet[58]=packet[59]=0;
    vally_u64 started=timer_milliseconds();
    if(!pcnet_send(packet,60))return 0;
    vally_u64 deadline=started+1500;
    while(timer_milliseconds()<deadline){
        vally_u32 length=0;if(pcnet_receive(packet,sizeof(packet),&length)<=0||length<14+20+8||read16(packet+12)!=ETH_IPV4)continue;
        const vally_u8 *reply_ip=packet+14;vally_u32 ihl=(reply_ip[0]&15U)*4U;
        if((reply_ip[0]>>4)!=4||reply_ip[9]!=1||ihl<20||length<14+ihl+8||read32(reply_ip+12)!=target)continue;
        const vally_u8 *reply=reply_ip+ihl;
        if(reply[0]!=0||reply[1]!=0||read16(reply+4)!=0x5641||read16(reply+6)!=1)continue;
        *elapsed_ms=(vally_u32)(timer_milliseconds()-started);return 1;
    }
    return 0;
}

#define TCP_FIN 0x01
#define TCP_SYN 0x02
#define TCP_RST 0x04
#define TCP_PSH 0x08
#define TCP_ACK 0x10
#define TCP_CHUNK 1200
static struct {
    vally_u32 ip,seq,peer_seq,acked,active,closed,rx_len;
    vally_u16 local_port,peer_port;
    vally_u8 mac[6],rx[8192];
} tcp;
static vally_u16 tcp_sum(vally_u32 src,vally_u32 dst,const vally_u8 *p,vally_u32 n){
    vally_u32 s=(src>>16)+(src&65535U)+(dst>>16)+(dst&65535U)+6U+n;
    for(vally_u32 i=0;i+1<n;i+=2)s+=((vally_u32)p[i]<<8)|p[i+1];
    if(n&1)s+=(vally_u32)p[n-1]<<8;
    while(s>>16)s=(s&65535U)+(s>>16);
    return (vally_u16)~s;
}
static int tcp_send_seg(vally_u8 flags,const void *data,vally_u32 len,int syn){
    vally_u32 h=syn?24:20,total=h+len;if(total>1460)return 0;
    copy(packet,tcp.mac,6);copy(packet+6,(const vally_u8 *)pcnet_mac_address(),6);put16(packet+12,ETH_IPV4);
    vally_u8 *ip=packet+14;ipv4_header(ip,net_config.address,tcp.ip,(vally_u16)total,6);
    vally_u8 *p=ip+20;fill(p,0,total);put16(p,tcp.local_port);put16(p+2,tcp.peer_port);
    put32(p+4,tcp.seq);put32(p+8,tcp.peer_seq);p[12]=(vally_u8)((h/4)<<4);p[13]=flags;
    vally_u32 window=sizeof(tcp.rx)-tcp.rx_len;if(window>65535U)window=65535U;put16(p+14,(vally_u16)window);
    if(syn){p[20]=2;p[21]=4;put16(p+22,1460);}
    if(len){const vally_u8 *src=(const vally_u8 *)data;for(vally_u32 i=0;i<len;++i)p[h+i]=src[i];}
    put16(p+16,tcp_sum(net_config.address,tcp.ip,p,total));
    vally_u32 frame=14+20+total;if(frame<60){fill(packet+frame,0,60-frame);frame=60;}return pcnet_send(packet,frame);
}
static int tcp_read_seg(vally_u32 *seq,vally_u32 *ack,vally_u8 *flags,const vally_u8 **data,vally_u32 *len){
    vally_u32 frame=0;if(pcnet_receive(packet,sizeof(packet),&frame)<=0||frame<54||read16(packet+12)!=ETH_IPV4)return 0;
    const vally_u8 *ip=packet+14;vally_u32 ihl=(ip[0]&15U)*4U,total=read16(ip+2);
    if((ip[0]>>4)!=4||ip[9]!=6||ihl<20||total<ihl+20||total>frame-14||
       read32(ip+12)!=tcp.ip||read32(ip+16)!=net_config.address)return 0;
    const vally_u8 *p=ip+ihl;vally_u32 n=total-ihl,h=(p[12]>>4)*4U;
    if(read16(p)!=tcp.peer_port||read16(p+2)!=tcp.local_port||h<20||h>n||
       tcp_sum(read32(ip+12),read32(ip+16),p,n)!=0)return 0;
    *seq=read32(p+4);*ack=read32(p+8);*flags=p[13];*data=p+h;*len=n-h;return 1;
}
static int tcp_poll(void){
    vally_u32 seq,ack,len;vally_u8 flags;const vally_u8 *data;
    if(!tcp_read_seg(&seq,&ack,&flags,&data,&len))return 0;
    if(flags&TCP_RST){tcp.closed=1;return -1;}
    if(flags&TCP_ACK)tcp.acked=ack;
    vally_u32 next=seq;
    if(len&&seq==tcp.peer_seq){
        vally_u32 room=sizeof(tcp.rx)-tcp.rx_len,take=len<room?len:room;
        for(vally_u32 i=0;i<take;++i)tcp.rx[tcp.rx_len+i]=data[i];
        tcp.rx_len+=take;tcp.peer_seq+=take;next+=take;(void)tcp_send_seg(TCP_ACK,0,0,0);
    }
    if((flags&TCP_FIN)&&next==tcp.peer_seq){++tcp.peer_seq;tcp.closed=1;(void)tcp_send_seg(TCP_ACK,0,0,0);}
    return 1;
}
int network_tcp_connect(vally_u32 address,vally_u16 port,vally_u32 timeout_ms){
    if(web_worker_busy()&&!web_worker_owns_network())return 0;
    if(!dhcp_ready||!address||!port||tcp.active)return 0;
    vally_u32 hop=((address&net_config.netmask)==(net_config.address&net_config.netmask))?address:net_config.gateway;
    if(!hop||!resolve_gateway_mac(hop,tcp.mac))return 0;
    tcp.ip=address;tcp.peer_port=port;tcp.local_port=(vally_u16)(49152U+timer_milliseconds()%16000U);
    tcp.seq=(vally_u32)timer_milliseconds()^address^net_config.address;tcp.peer_seq=0;tcp.acked=tcp.seq;tcp.closed=0;tcp.rx_len=0;
    vally_u64 started=timer_milliseconds();
    for(vally_u32 tries=0;tries<3&&timer_milliseconds()-started<timeout_ms;++tries){
        if(!tcp_send_seg(TCP_SYN,0,0,1))return 0;
        vally_u64 until=timer_milliseconds()+1000;
        while(timer_milliseconds()<until&&timer_milliseconds()-started<timeout_ms){
            if(web_worker_checkpoint())return 0;
            vally_u32 seq,ack,len;vally_u8 flags;const vally_u8 *data;
            if(!tcp_read_seg(&seq,&ack,&flags,&data,&len))continue;
            if((flags&(TCP_SYN|TCP_ACK))==(TCP_SYN|TCP_ACK)&&ack==tcp.seq+1){
                tcp.peer_seq=seq+1;++tcp.seq;tcp.acked=tcp.seq;tcp.active=1;(void)tcp_send_seg(TCP_ACK,0,0,0);return 1;
            }
            if(flags&TCP_RST)return 0;
        }
    }
    return 0;
}
int network_tcp_send(const void *data,vally_u32 length){
    if(!tcp.active||tcp.closed||(!data&&length))return 0;
    const vally_u8 *src=(const vally_u8 *)data;vally_u32 sent=0;
    while(sent<length){
        vally_u32 n=length-sent;if(n>TCP_CHUNK)n=TCP_CHUNK;
        vally_u32 start=tcp.seq,end=start+n;int ok=0;
        for(vally_u32 tries=0;tries<3&&!ok;++tries){
            if(!tcp_send_seg(TCP_ACK|TCP_PSH,src+sent,n,0))return (int)sent;
            vally_u64 until=timer_milliseconds()+1000;
            while(timer_milliseconds()<until){
                if(web_worker_checkpoint())return (int)sent;
                (void)tcp_poll();if((int)(tcp.acked-end)>=0){ok=1;break;}if(tcp.closed)break;
            }
        }
        if(!ok)return (int)sent;
        tcp.seq=end;sent+=n;
    }
    return (int)sent;
}
int network_tcp_receive(void *buffer,vally_u32 capacity,vally_u32 *length,vally_u32 timeout_ms){
    if(length)*length=0;
    if(!tcp.active||!buffer||!capacity||!length)return -1;
    vally_u64 until=timer_milliseconds()+timeout_ms;
    while(!tcp.rx_len&&!tcp.closed&&timer_milliseconds()<until){
        if(web_worker_checkpoint())return -1;
        (void)tcp_poll();
    }
    vally_u32 n=tcp.rx_len<capacity?tcp.rx_len:capacity;vally_u8 *dst=(vally_u8 *)buffer;
    for(vally_u32 i=0;i<n;++i)dst[i]=tcp.rx[i];
    for(vally_u32 i=n;i<tcp.rx_len;++i)tcp.rx[i-n]=tcp.rx[i];
    tcp.rx_len-=n;*length=n;
    if(n)(void)tcp_send_seg(TCP_ACK,0,0,0); /* Reopen the advertised receive window after draining data. */
    return n?1:0;
}
void network_tcp_close(void){
    if(!tcp.active)return;
    (void)tcp_send_seg(TCP_FIN|TCP_ACK,0,0,0);++tcp.seq;tcp.active=0;tcp.closed=1;
}

int network_udp_send(vally_u32 destination,vally_u16 source_port,vally_u16 destination_port,
                     const void *payload,vally_u32 payload_length){
    if(!dhcp_ready||!destination||!source_port||!destination_port||payload_length>1472||
       (!payload&&payload_length))return 0;
    vally_u32 next_hop=((destination&net_config.netmask)==(net_config.address&net_config.netmask))?destination:net_config.gateway;
    vally_u8 destination_mac[6];if(!next_hop||!resolve_gateway_mac(next_hop,destination_mac))return 0;
    copy(packet,destination_mac,6);copy(packet+6,(const vally_u8 *)pcnet_mac_address(),6);put16(packet+12,ETH_IPV4);
    vally_u8 *ip=packet+14;ipv4_header(ip,net_config.address,destination,(vally_u16)(8+payload_length),17);
    vally_u8 *udp=ip+20;put16(udp,source_port);put16(udp+2,destination_port);
    put16(udp+4,(vally_u16)(8+payload_length));put16(udp+6,0);
    const vally_u8 *src=(const vally_u8 *)payload;
    for(vally_u32 i=0;i<payload_length;++i)udp[8+i]=src[i];
    vally_u32 frame_length=14+20+8+payload_length;
    if(frame_length<60){fill(packet+frame_length,0,60-frame_length);frame_length=60;}
    return pcnet_send(packet,frame_length);
}
int network_udp_receive(vally_u16 port,vally_u32 *source,vally_u16 *source_port,
                        void *payload,vally_u32 capacity,vally_u32 *length,vally_u32 timeout_ms){
    if(length)*length=0;
    if(!dhcp_ready||!port||!source||!source_port||!payload||!capacity||!length)return -1;
    vally_u64 deadline=timer_milliseconds()+timeout_ms;
    while(timer_milliseconds()<deadline){
        vally_u32 frame_length=0;
        if(pcnet_receive(packet,sizeof(packet),&frame_length)<=0||frame_length<14+20+8||read16(packet+12)!=ETH_IPV4)continue;
        const vally_u8 *ip=packet+14;vally_u32 ihl=(ip[0]&15U)*4U;
        if((ip[0]>>4)!=4||ip[9]!=17||ihl<20||frame_length<14+ihl+8)continue;
        vally_u32 ip_length=read16(ip+2),udp_length;
        if(ip_length<ihl+8||ip_length>frame_length-14)continue;
        const vally_u8 *udp=ip+ihl;udp_length=read16(udp+4);
        if(read16(udp+2)!=port||udp_length<8||udp_length>ip_length-ihl)continue;
        vally_u32 bytes=udp_length-8;if(bytes>capacity)return -1;
        const vally_u8 *src=udp+8;vally_u8 *dst=(vally_u8 *)payload;
        for(vally_u32 i=0;i<bytes;++i)dst[i]=src[i];
        *source=read32(ip+12);*source_port=read16(udp);*length=bytes;return 1;
    }
    return 0;
}
static vally_u32 dns_log_text(char *out,vally_u32 pos,vally_u32 cap,const char *text){
    while(text&&*text&&pos+1<cap)out[pos++]=*text++;
    out[pos]=0;return pos;
}
static vally_u32 dns_log_number(char *out,vally_u32 pos,vally_u32 cap,vally_u64 value){
    char digits[20];vally_u32 n=0;
    do{digits[n++]=(char)('0'+value%10U);value/=10U;}while(value&&n<sizeof(digits));
    while(n&&pos+1<cap)out[pos++]=digits[--n];out[pos]=0;return pos;
}
static vally_u32 dns_log_ip(char *out,vally_u32 pos,vally_u32 cap,vally_u32 ip){
    for(vally_u32 i=0;i<4;++i){if(i&&pos+1<cap)out[pos++]='.';pos=dns_log_number(out,pos,cap,(ip>>(24-i*8))&255U);}
    return pos;
}
static void dns_log_event(const char *stage,const char *hostname,vally_u32 server,
                          vally_u32 address,vally_u32 detail){
    char line[192]={0};vally_u32 p=0;
    p=dns_log_text(line,p,sizeof(line),"DNS_EVENT uptime_ms=");
    p=dns_log_number(line,p,sizeof(line),timer_milliseconds());
    p=dns_log_text(line,p,sizeof(line)," stage=");p=dns_log_text(line,p,sizeof(line),stage);
    p=dns_log_text(line,p,sizeof(line)," host=");
    for(vally_u32 i=0;hostname&&hostname[i]&&i<80&&p+1<sizeof(line);++i){
        unsigned char ch=(unsigned char)hostname[i];line[p++]=(ch>=33&&ch<=126)?(char)ch:'_';
    }
    line[p]=0;p=dns_log_text(line,p,sizeof(line)," server=");p=dns_log_ip(line,p,sizeof(line),server);
    p=dns_log_text(line,p,sizeof(line)," answer=");p=dns_log_ip(line,p,sizeof(line),address);
    p=dns_log_text(line,p,sizeof(line)," detail=");p=dns_log_number(line,p,sizeof(line),detail);
    if(p+1<sizeof(line))line[p++]='\n';(void)fs_append("","SYSTEM.LOG",line,p);
}
static int dns_resolve_server(const char *hostname,vally_u32 *address,vally_u32 dns_server){
    if(!dhcp_ready||!hostname||!hostname[0]||!address||!dns_server)return 0;
    vally_u8 dest_mac[6];vally_u32 next_hop=((dns_server&net_config.netmask)==(net_config.address&net_config.netmask))?dns_server:net_config.gateway;
    if(!next_hop||!resolve_gateway_mac(next_hop,dest_mac)){dns_log_event("ARP_FAIL",hostname,dns_server,0,next_hop);return 0;}
    vally_u8 query[512];fill(query,0,sizeof(query));
    vally_u16 transaction=(vally_u16)(timer_milliseconds()^net_config.address^dns_server);
    for(vally_u32 i=0;hostname[i];++i)transaction=(vally_u16)(transaction*33U^(vally_u8)hostname[i]);
    if(!transaction)transaction=1;
    put16(query,transaction);put16(query+2,0x0100);put16(query+4,1);
    vally_u32 q=12,pos=0;
    while(hostname[pos]){vally_u32 end=pos;while(hostname[end]&&hostname[end]!='.')++end;vally_u32 n=end-pos;if(!n||n>63||q+n+6>=sizeof(query))return 0;query[q++]=(vally_u8)n;for(vally_u32 i=0;i<n;++i){char ch=hostname[pos+i];query[q++]=(vally_u8)(ch>='A'&&ch<='Z'?ch+32:ch);}pos=end;if(hostname[pos]=='.')++pos;else if(hostname[pos])return 0;}
    query[q++]=0;put16(query+q,1);put16(query+q+2,1);q+=4;
    fill(packet,0,14);copy(packet,dest_mac,6);copy(packet+6,(const vally_u8 *)pcnet_mac_address(),6);put16(packet+12,ETH_IPV4);
    vally_u8 *ip=packet+14;ipv4_header(ip,net_config.address,dns_server,(vally_u16)(8+q),17);
    vally_u8 *udp=ip+20;put16(udp,49152);put16(udp+2,53);put16(udp+4,(vally_u16)(8+q));put16(udp+6,0);copy(udp+8,query,q);
    if(!pcnet_send(packet,14+20+8+q)){dns_log_event("TX_FAIL",hostname,dns_server,0,q);return 0;}
    vally_u64 until=timer_milliseconds()+1500;
    while(timer_milliseconds()<until){
        if(web_worker_checkpoint())return 0;
        vally_u32 len=0;if(pcnet_receive(packet,sizeof(packet),&len)<=0||len<42||read16(packet+12)!=ETH_IPV4)continue;
        const vally_u8 *rip=packet+14;vally_u32 ihl=(rip[0]&15U)*4U;if((rip[0]>>4)!=4||rip[9]!=17||len<14+ihl+8+12)continue;
        const vally_u8 *ru= rip+ihl;vally_u32 udp_length=read16(ru+4);
        if(read16(ru)!=53||read16(ru+2)!=49152||udp_length<20||14+ihl+udp_length>len)continue;
        const vally_u8 *dns=ru+8;vally_u32 dn=udp_length-8;
        if(read16(dns)!=transaction||(read16(dns+2)&0x800f)!=0x8000||
           read16(dns+4)!=1||read16(dns+6)==0||dn<q)continue;
        vally_u32 question_matches=1;
        for(vally_u32 i=12;i<q;++i)if(dns[i]!=query[i]){question_matches=0;break;}
        if(!question_matches)continue;
        vally_u32 off=12;if(!skip_dns_name(dns,dn,&off)||off+4>dn)continue;off+=4;
        vally_u16 answers=read16(dns+6);
        for(vally_u32 a=0;a<answers&&off+12<=dn;++a){
            if(!skip_dns_name(dns,dn,&off)||off+10>dn)break;
            vally_u16 type=read16(dns+off),klass=read16(dns+off+2),rdlen=read16(dns+off+8);off+=10;
            if(off+rdlen>dn)break;
            if(type==1&&klass==1&&rdlen==4){*address=read32(dns+off);dns_log_event("ANSWER",hostname,dns_server,*address,answers);return 1;}
            off+=rdlen;
        }
    }
    dns_log_event("TIMEOUT_OR_NO_A",hostname,dns_server,0,0);
    return 0;
}

int network_dns_resolve(const char *hostname,vally_u32 *address){
    if(web_worker_busy()&&!web_worker_owns_network())return 0;
    if(!dhcp_ready||!hostname||!hostname[0]||!address||!net_config.dns)return 0;
    if(dns_resolve_server(hostname,address,net_config.dns))return 1;
    /* QEMU/VirtualBox NAT exposes its DNS proxy at 10.0.2.3. */
    if(net_config.address==0x0a00020fU&&net_config.gateway==0x0a000202U&&
       net_config.dns!=0x0a000203U)
        return dns_resolve_server(hostname,address,0x0a000203U);
    return 0;
}
