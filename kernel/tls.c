#include "tls.h"
#include "web_worker.h"
#include "network.h"
#include "fs.h"
#include "interrupts.h"
#include "keyboard.h"
#include <bearssl.h>

#define TLS_REQUEST_CAP 1024
#define TLS_IO_TIMEOUT 10000U
#define TLS_REQUEST_TIMEOUT 15000U
#define TLS_POLL_INTERVAL 100U

extern const br_x509_trust_anchor vally_ca_anchors[];
extern const unsigned int vally_ca_anchor_count;
extern int efi_get_time(vally_system_time *time);

static br_ssl_client_context tls_client;
static br_x509_minimal_context tls_x509;
static br_sslio_context tls_io;
static unsigned char tls_buffer[BR_SSL_BUFSIZE_BIDI];
static char tls_request[TLS_REQUEST_CAP];
static int tls_busy;
static vally_u64 tls_deadline_ms;
static vally_u32 tls_status;
static vally_u32 tls_wire_sent,tls_wire_received,tls_read_calls,tls_write_calls;
static vally_u32 tls_last_read,tls_last_write;
static int tls_ssl_error;
static vally_u32 tls_cert_date_error;
static vally_system_time tls_clock_snapshot;
static vally_u32 tls_clock_valid,tls_clock_utc_adjusted;
static vally_u32 tls_log_text(char *out,vally_u32 pos,vally_u32 cap,const char *text){
    while(text&&*text&&pos+1<cap)out[pos++]=*text++;
    out[pos]=0;return pos;
}
static vally_u32 tls_log_number(char *out,vally_u32 pos,vally_u32 cap,vally_u64 value){
    char digits[20];vally_u32 n=0;
    do{digits[n++]=(char)('0'+value%10U);value/=10U;}while(value&&n<sizeof(digits));
    while(n&&pos+1<cap)out[pos++]=digits[--n];out[pos]=0;return pos;
}
static vally_u32 tls_log_signed(char *out,vally_u32 pos,vally_u32 cap,short value){
    if(value<0){if(pos+1<cap)out[pos++]='-';return tls_log_number(out,pos,cap,(vally_u32)(-(int)value));}
    return tls_log_number(out,pos,cap,(vally_u32)value);
}
static vally_u32 tls_log_ip(char *out,vally_u32 pos,vally_u32 cap,vally_u32 ip){
    for(vally_u32 i=0;i<4;++i){if(i&&pos+1<cap)out[pos++]='.';pos=tls_log_number(out,pos,cap,(ip>>(24-i*8))&255U);}
    return pos;
}
static void tls_log_event(const char *stage,const char *host,vally_u32 ip,
                          vally_u32 code,vally_u32 bytes,int error,int state){
    char line[384]={0};vally_u32 p=0;
    p=tls_log_text(line,p,sizeof(line),"TLS_EVENT uptime_ms=");
    p=tls_log_number(line,p,sizeof(line),timer_milliseconds());
    p=tls_log_text(line,p,sizeof(line)," stage=");p=tls_log_text(line,p,sizeof(line),stage);
    p=tls_log_text(line,p,sizeof(line)," host=");
    for(vally_u32 i=0;host&&host[i]&&i<80&&p+1<sizeof(line);++i){
        unsigned char ch=(unsigned char)host[i];line[p++]=(ch>=33&&ch<=126)?(char)ch:'_';
    }
    line[p]=0;p=tls_log_text(line,p,sizeof(line)," ip=");p=tls_log_ip(line,p,sizeof(line),ip);
    p=tls_log_text(line,p,sizeof(line)," code=");p=tls_log_number(line,p,sizeof(line),code);
    p=tls_log_text(line,p,sizeof(line)," bytes=");p=tls_log_number(line,p,sizeof(line),bytes);
    p=tls_log_text(line,p,sizeof(line)," ssl_error=");p=tls_log_number(line,p,sizeof(line),(vally_u32)error);
    p=tls_log_text(line,p,sizeof(line)," ssl_state=");p=tls_log_number(line,p,sizeof(line),(vally_u32)state);
    p=tls_log_text(line,p,sizeof(line)," wire_tx=");p=tls_log_number(line,p,sizeof(line),tls_wire_sent);
    p=tls_log_text(line,p,sizeof(line)," wire_rx=");p=tls_log_number(line,p,sizeof(line),tls_wire_received);
    p=tls_log_text(line,p,sizeof(line)," read_calls=");p=tls_log_number(line,p,sizeof(line),tls_read_calls);
    p=tls_log_text(line,p,sizeof(line)," write_calls=");p=tls_log_number(line,p,sizeof(line),tls_write_calls);
    p=tls_log_text(line,p,sizeof(line)," last_read=");p=tls_log_number(line,p,sizeof(line),tls_last_read);
    p=tls_log_text(line,p,sizeof(line)," last_write=");p=tls_log_number(line,p,sizeof(line),tls_last_write);
    p=tls_log_text(line,p,sizeof(line)," rtc_valid=");p=tls_log_number(line,p,sizeof(line),tls_clock_valid);
    if(tls_clock_valid){
        p=tls_log_text(line,p,sizeof(line)," rtc=");p=tls_log_number(line,p,sizeof(line),tls_clock_snapshot.year);
        if(p+1<sizeof(line))line[p++]='-';p=tls_log_number(line,p,sizeof(line),tls_clock_snapshot.month);
        if(p+1<sizeof(line))line[p++]='-';p=tls_log_number(line,p,sizeof(line),tls_clock_snapshot.day);
        if(p+1<sizeof(line))line[p++]='T';p=tls_log_number(line,p,sizeof(line),tls_clock_snapshot.hour);
        if(p+1<sizeof(line))line[p++]=':';p=tls_log_number(line,p,sizeof(line),tls_clock_snapshot.minute);
        if(p+1<sizeof(line))line[p++]=':';p=tls_log_number(line,p,sizeof(line),tls_clock_snapshot.second);
        p=tls_log_text(line,p,sizeof(line)," tz_min=");
        if(tls_clock_snapshot.timezone==2047)p=tls_log_text(line,p,sizeof(line),"UNSPECIFIED");
        else p=tls_log_signed(line,p,sizeof(line),tls_clock_snapshot.timezone);
        p=tls_log_text(line,p,sizeof(line)," daylight=");p=tls_log_number(line,p,sizeof(line),tls_clock_snapshot.daylight);
        p=tls_log_text(line,p,sizeof(line)," utc_adjusted=");p=tls_log_number(line,p,sizeof(line),tls_clock_utc_adjusted);
    }
    p=tls_log_text(line,p,sizeof(line)," ssl_reason=");
    p=tls_log_text(line,p,sizeof(line),error==BR_ERR_X509_EXPIRED?"X509_EXPIRED":error==BR_ERR_IO?"IO":"OTHER");
    if(p+1<sizeof(line))line[p++]='\n';
    (void)fs_append("","SYSTEM.LOG",line,p);
}
static void tls_clear_state(void){
    for(vally_u32 i=0;i<sizeof(tls_request);++i)tls_request[i]=0;
    for(vally_u32 i=0;i<sizeof(tls_buffer);++i)tls_buffer[i]=0;
    for(vally_u32 i=0;i<sizeof(tls_client);++i)((unsigned char *)&tls_client)[i]=0;
    for(vally_u32 i=0;i<sizeof(tls_x509);++i)((unsigned char *)&tls_x509)[i]=0;
    for(vally_u32 i=0;i<sizeof(tls_io);++i)((unsigned char *)&tls_io)[i]=0;
}

static int tls_rdrand32(vally_u32 *value){
    unsigned char ready=0;
    __asm__ volatile(".byte 0x0f,0xc7,0xf0; setc %1"
                     : "=a"(*value),"=qm"(ready)::"cc");
    return ready!=0;
}
static int tls_rdrand_available(void){
    vally_u32 a=1,b,c,d;
    __asm__ volatile("cpuid":"+a"(a),"=b"(b),"=c"(c),"=d"(d));
    return (c&(1U<<30))!=0;
}
static int tls_rdrand_seed(const br_prng_class **ctx){
    unsigned char seed[32];
    if(!ctx||!*ctx||!tls_rdrand_available())return 0;
    for(vally_u32 i=0;i<8;++i){
        vally_u32 word=0;int ok=0;
        for(vally_u32 tries=0;tries<10&&!ok;++tries)
            ok=tls_rdrand32(&word)&&word!=0&&word!=0xffffffffU;
        if(!ok)return 0;
        seed[i*4]=(unsigned char)word;seed[i*4+1]=(unsigned char)(word>>8);
        seed[i*4+2]=(unsigned char)(word>>16);seed[i*4+3]=(unsigned char)(word>>24);
    }
    (*ctx)->update(ctx,seed,sizeof(seed));
    for(vally_u32 i=0;i<sizeof(seed);++i)seed[i]=0;
    return 1;
}
br_prng_seeder br_prng_seeder_system(const char **name){
    if(name)*name=tls_rdrand_available()?"RDRAND":"none";
    return tls_rdrand_available()?tls_rdrand_seed:0;
}
static int tls_read(void *context,unsigned char *data,size_t capacity){
    (void)context;
    for(;;){
        if(!web_worker_owns_network()&&keyboard_cancel_requested()){tls_status=TLS_STATUS_CANCELLED;return -1;}
        vally_u64 now=timer_milliseconds();
        if(now>=tls_deadline_ms){tls_status=TLS_STATUS_TIMEOUT;return -1;}
        vally_u64 remaining=tls_deadline_ms-now;
        vally_u32 timeout=remaining<TLS_POLL_INTERVAL?(vally_u32)remaining:TLS_POLL_INTERVAL;
        vally_u32 received=0;
        int result=network_tcp_receive(data,(vally_u32)capacity,&received,timeout);
        ++tls_read_calls;tls_last_read=(vally_u32)result;
        if(result>0){tls_wire_received+=received;return (int)received;}
        if(result<0)return -1;
    }
}
static int tls_write(void *context,const unsigned char *data,size_t length){
    (void)context;if(!web_worker_owns_network()&&keyboard_cancel_requested()){tls_status=TLS_STATUS_CANCELLED;return -1;}
    if(timer_milliseconds()>=tls_deadline_ms){tls_status=TLS_STATUS_TIMEOUT;return -1;}
    int result=network_tcp_send(data,(vally_u32)length);
    ++tls_write_calls;tls_last_write=(vally_u32)result;
    if(result>0)tls_wire_sent+=(vally_u32)result;
    return result;
}
static int tls_append(vally_u32 *used,const char *text,vally_u32 cap){
    for(vally_u32 i=0;text[i];++i){if(*used+1>=cap)return 0;tls_request[(*used)++]=text[i];}
    return 1;
}
static vally_u32 tls_unix_days(vally_u32 y,vally_u32 m,vally_u32 d){
    int year=(int)y,month=(int)m;
    year-=month<=2;
    int era=(year>=0?year:year-399)/400;
    unsigned yoe=(unsigned)(year-era*400);
    unsigned doy=(153U*(unsigned)(month+(month>2?-3:9))+2U)/5U+d-1U;
    unsigned doe=yoe*365U+yoe/4U-yoe/100U+doy;
    return (vally_u32)(era*146097+(int)doe-719468);
}
static int tls_set_time(void){
    vally_system_time time={0};
    tls_clock_valid=0;tls_clock_utc_adjusted=0;
    if(!efi_get_time(&time)||time.year<2020||time.month<1||time.month>12||
       time.day<1||time.day>31||time.hour>23||time.minute>59||time.second>60||
       (time.timezone!=2047&&(time.timezone < -1440||time.timezone > 1440)))return 0;
    tls_clock_snapshot=time;tls_clock_valid=1;
    vally_u64 days=tls_unix_days(time.year,time.month,time.day);
    vally_u64 seconds=(vally_u64)time.hour*3600U+(vally_u64)time.minute*60U+time.second;
    if(time.timezone!=2047){
        long long utc=(long long)(days*86400ULL+seconds)+(long long)time.timezone*60LL;
        if(utc<0)return 0;
        days=(vally_u64)utc/86400ULL;seconds=(vally_u64)utc%86400ULL;tls_clock_utc_adjusted=1;
    }
    /* BearSSL counts days from year 0; tls_unix_days() returns Unix-epoch days. */
    br_x509_minimal_set_time(&tls_x509,(vally_u32)(days+719528ULL),(vally_u32)seconds);
    return 1;
}
static int tls_safe_text(const char *text,int path){
    if(!text||!text[0])return 0;
    for(vally_u32 i=0;text[i];++i){
        unsigned char ch=(unsigned char)text[i];
        if(ch<33||ch>126||ch=='\\'||(path&&(ch=='\r'||ch=='\n')))return 0;
        if(!path&&(ch=='/'||ch=='?'||ch=='#'||ch=='@'))return 0;
    }
    return 1;
}
static int tls_append_number(vally_u32 *used,vally_u32 value,vally_u32 cap){
    char digits[10];vally_u32 n=0;
    do{digits[n++]=(char)('0'+value%10U);value/=10U;}while(value&&n<sizeof(digits));
    while(n)if(*used+1<cap)tls_request[(*used)++]=digits[--n];else return 0;
    return 1;
}
static int tls_https_request(const char *method,vally_u32 address,const char *hostname,const char *path,
                             const char *token,const void *body,vally_u32 body_length,
                             void *response,vally_u32 capacity,vally_u32 *length){
    if(length)*length=0;
    if(!address||!tls_safe_text(hostname,0)||!tls_safe_text(path,1)||
       (token&&!tls_safe_text(token,0))||(!body&&body_length)||!response||capacity<1||!length||tls_busy)return 0;
    tls_status=TLS_STATUS_OK;tls_ssl_error=0;tls_cert_date_error=0;
    tls_busy=1;tls_deadline_ms=timer_milliseconds()+(capacity>1048576U?180000U:TLS_REQUEST_TIMEOUT);
    tls_wire_sent=tls_wire_received=tls_read_calls=tls_write_calls=0;
    tls_last_read=tls_last_write=0;tls_clear_state();
    if(!network_tcp_connect(address,443,8000)){
        tls_status=TLS_STATUS_TCP_CONNECT;
        tls_log_event("TCP_CONNECT_FAIL",hostname,address,0,0,0,0);
        tls_clear_state();tls_busy=0;return 0;
    }
    br_ssl_client_init_full(&tls_client,&tls_x509,vally_ca_anchors,vally_ca_anchor_count);
    if(!tls_set_time()){
        tls_status=TLS_STATUS_RTC;
        network_tcp_close();tls_log_event("RTC_TIME_INVALID",hostname,address,0,0,0,0);
        tls_clear_state();tls_busy=0;return 0;
    }
    br_ssl_engine_set_buffer(&tls_client.eng,tls_buffer,sizeof(tls_buffer),1);
    if(!br_ssl_client_reset(&tls_client,hostname,0)){
        tls_status=TLS_STATUS_HANDSHAKE;
        tls_ssl_error=br_ssl_engine_last_error(&tls_client.eng);
        network_tcp_close();tls_log_event("TLS_HANDSHAKE_INIT_FAIL",hostname,address,0,0,
            tls_ssl_error,br_ssl_engine_current_state(&tls_client.eng));
        tls_clear_state();tls_busy=0;return 0;
    }
    br_sslio_init(&tls_io,&tls_client.eng,tls_read,0,tls_write,0);
    vally_u32 used=0;
    int request_ok=tls_append(&used,method,sizeof(tls_request))&&tls_append(&used," ",sizeof(tls_request))&&
        tls_append(&used,path,sizeof(tls_request))&&tls_append(&used," HTTP/1.1\r\nHost: ",sizeof(tls_request))&&
        tls_append(&used,hostname,sizeof(tls_request))&&
        tls_append(&used,token?"\r\nUser-Agent: VallyOS/1.0\r\nAccept: application/vnd.github+json\r\nAccept-Encoding: identity\r\nConnection: close\r\n":"\r\nUser-Agent: VallyOS/1.0\r\nAccept: text/html,text/plain\r\nAccept-Encoding: identity\r\nConnection: close\r\n",sizeof(tls_request));
    if(request_ok&&token)request_ok=tls_append(&used,"Authorization: Bearer ",sizeof(tls_request))&&
        tls_append(&used,token,sizeof(tls_request))&&tls_append(&used,"\r\n",sizeof(tls_request));
    if(request_ok&&body_length)request_ok=tls_append(&used,"Content-Type: application/json\r\nContent-Length: ",sizeof(tls_request))&&
        tls_append_number(&used,body_length,sizeof(tls_request))&&tls_append(&used,"\r\n",sizeof(tls_request));
    if(request_ok)request_ok=tls_append(&used,"\r\n",sizeof(tls_request));
    if(!request_ok||br_sslio_write_all(&tls_io,tls_request,used)<0||
       (body_length&&br_sslio_write_all(&tls_io,(const unsigned char *)body,body_length)<0)||br_sslio_flush(&tls_io)<0){
        tls_status=TLS_STATUS_WRITE;
        int error=br_ssl_engine_last_error(&tls_client.eng);tls_ssl_error=error;
        tls_cert_date_error=error==BR_ERR_X509_EXPIRED;
        int state=br_ssl_engine_current_state(&tls_client.eng);
        network_tcp_close();tls_log_event("HTTPS_WRITE_FAIL",hostname,address,0,0,error,state);
        tls_clear_state();tls_busy=0;return 0;
    }
    unsigned char *out=(unsigned char *)response;vally_u32 total=0;int read_result=0;
    while(total<capacity){
        read_result=br_sslio_read(&tls_io,out+total,capacity-total);
        if(read_result<=0)break; /* BearSSL returns zero at clean TLS EOF. */
        total+=(vally_u32)read_result;
    }
    int error=br_ssl_engine_last_error(&tls_client.eng),state=br_ssl_engine_current_state(&tls_client.eng);
    tls_ssl_error=error;tls_cert_date_error=error==BR_ERR_X509_EXPIRED;
    network_tcp_close();
    const char *read_stage=total?(error==0?"HTTPS_COMPLETE":"HTTPS_PARTIAL"):
        (state==BR_SSL_CLOSED&&error==0?"TLS_CLOSED_EMPTY":"HTTPS_READ_FAIL");
    if(!total&&tls_status!=TLS_STATUS_CANCELLED&&tls_status!=TLS_STATUS_TIMEOUT)tls_status=(state==BR_SSL_CLOSED&&error==0)?TLS_STATUS_CLOSED_EMPTY:TLS_STATUS_READ;
    else if(error!=0&&tls_status!=TLS_STATUS_CANCELLED&&tls_status!=TLS_STATUS_TIMEOUT)tls_status=TLS_STATUS_PARTIAL;
    tls_log_event(read_stage,hostname,address,(vally_u32)read_result,total,error,state);
    tls_clear_state();tls_busy=0;
    if(!total||(error!=0&&error!=BR_ERR_IO))return 0;
    *length=total;return state==BR_SSL_CLOSED&&error==0?1:2;
}
vally_u32 tls_last_status(void){return tls_status;}
int tls_last_ssl_error(void){return tls_ssl_error;}
int tls_last_certificate_date_error(void){return tls_cert_date_error!=0;}
int tls_https_get(vally_u32 address,const char *hostname,const char *path,void *response,vally_u32 capacity,vally_u32 *length){
    return tls_https_request("GET",address,hostname,path,0,0,0,response,capacity,length);
}
int tls_https_put_json(vally_u32 address,const char *hostname,const char *path,const char *token,
                       const void *body,vally_u32 body_length,void *response,vally_u32 capacity,vally_u32 *length){
    if(!token||!token[0])return 0;
    return tls_https_request("PUT",address,hostname,path,token,body,body_length,response,capacity,length);
}
