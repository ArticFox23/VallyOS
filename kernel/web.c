#include "web.h"
#include "web_worker.h"
#include "network.h"
#include "tls.h"
#include "fs.h"
#include "memory.h"
#include "interrupts.h"

extern int efi_get_time(vally_system_time *time);

#define WEB_RESPONSE_CAP 131072U
#define WEB_TEXT_CAP 8192U
#define WEB_URL_CAP 256U
#define WEB_HOST_CAP 128U
#define WEB_PATH_CAP 768U
#define WEB_LINK_LIMIT 24U
#define WEB_HISTORY_LIMIT 8U

static unsigned char response[WEB_RESPONSE_CAP];
static unsigned char body[WEB_RESPONSE_CAP];
static char page_text[WEB_TEXT_CAP],status_text[96],current_url[WEB_URL_CAP];
static char links[WEB_LINK_LIMIT][WEB_URL_CAP];
static vally_u32 link_start[WEB_LINK_LIMIT],link_end[WEB_LINK_LIMIT];
static char history[WEB_HISTORY_LIMIT][WEB_URL_CAP];
static vally_u32 link_count,history_count,history_pos;
static int response_truncated;

static vally_u32 log_text(char *out,vally_u32 pos,vally_u32 cap,const char *text){
    while(text&&*text&&pos+1<cap)out[pos++]=*text++;
    out[pos]=0;return pos;
}
static vally_u32 log_number(char *out,vally_u32 pos,vally_u32 cap,vally_u64 value){
    char digits[20];vally_u32 n=0;
    do{digits[n++]=(char)('0'+value%10U);value/=10U;}while(value&&n<sizeof(digits));
    while(n&&pos+1<cap)out[pos++]=digits[--n];out[pos]=0;return pos;
}
static vally_u32 log_pair(char *out,vally_u32 pos,vally_u32 cap,vally_u32 value){
    if(value<10&&pos+1<cap)out[pos++]='0';
    return log_number(out,pos,cap,value);
}
static vally_u32 log_ip(char *out,vally_u32 pos,vally_u32 cap,vally_u32 ip){
    for(vally_u32 i=0;i<4;++i){if(i&&pos+1<cap)out[pos++]='.';pos=log_number(out,pos,cap,(ip>>(24-i*8))&255U);}
    return pos;
}
static vally_u32 log_safe_text(char *out,vally_u32 pos,vally_u32 cap,const char *text,vally_u32 max){
    for(vally_u32 i=0;text&&text[i]&&i<max&&pos+1<cap;++i){
        unsigned char ch=(unsigned char)text[i];out[pos++]=(ch>=33&&ch<=126)?(char)ch:'_';
    }
    out[pos]=0;return pos;
}
static void log_web_event(const char *stage,const char *host,vally_u32 ip,vally_u32 code,vally_u32 bytes){
    char line[384]={0};vally_u32 p=0;vally_system_time now={0};
    p=log_text(line,p,sizeof(line),"WEB_EVENT time=");
    if(efi_get_time(&now)&&now.year>=2020){
        p=log_number(line,p,sizeof(line),now.year);if(p+1<sizeof(line))line[p++]='-';
        p=log_pair(line,p,sizeof(line),now.month);if(p+1<sizeof(line))line[p++]='-';
        p=log_pair(line,p,sizeof(line),now.day);if(p+1<sizeof(line))line[p++]='T';
        p=log_pair(line,p,sizeof(line),now.hour);if(p+1<sizeof(line))line[p++]=':';
        p=log_pair(line,p,sizeof(line),now.minute);if(p+1<sizeof(line))line[p++]=':';
        p=log_pair(line,p,sizeof(line),now.second);
    }else p=log_number(line,p,sizeof(line),timer_milliseconds());
    p=log_text(line,p,sizeof(line)," uptime_ms=");p=log_number(line,p,sizeof(line),timer_milliseconds());
    p=log_text(line,p,sizeof(line)," stage=");p=log_safe_text(line,p,sizeof(line),stage,32);
    p=log_text(line,p,sizeof(line)," host=");p=log_safe_text(line,p,sizeof(line),host,96);
    p=log_text(line,p,sizeof(line)," ip=");p=log_ip(line,p,sizeof(line),ip);
    p=log_text(line,p,sizeof(line)," code=");p=log_number(line,p,sizeof(line),code);
    p=log_text(line,p,sizeof(line)," bytes=");p=log_number(line,p,sizeof(line),bytes);
    vally_ipv4_config cfg={0};int ready=network_get_ipv4_config(&cfg);
    p=log_text(line,p,sizeof(line)," dhcp=");p=log_number(line,p,sizeof(line),(vally_u32)ready);
    p=log_text(line,p,sizeof(line)," local=");p=log_ip(line,p,sizeof(line),cfg.address);
    p=log_text(line,p,sizeof(line)," gateway=");p=log_ip(line,p,sizeof(line),cfg.gateway);
    p=log_text(line,p,sizeof(line)," dns=");p=log_ip(line,p,sizeof(line),cfg.dns);
    p=log_text(line,p,sizeof(line)," ram_free_pages=");p=log_number(line,p,sizeof(line),memory_available_pages());
    p=log_text(line,p,sizeof(line)," fs_read=");p=log_number(line,p,sizeof(line),fs_bytes_read());
    p=log_text(line,p,sizeof(line)," fs_written=");p=log_number(line,p,sizeof(line),fs_bytes_written());
    if(p+1<sizeof(line))line[p++]='\n';
    (void)fs_append("","SYSTEM.LOG",line,p);
}
static void copy_string(char *out,const char *in,vally_u32 cap){
    vally_u32 i=0;if(!cap)return;
    while(i+1<cap&&in[i]){out[i]=in[i];++i;}out[i]=0;
}
static int equal_ci(const char *a,const char *b){
    while(*a&&*b){char x=*a,y=*b;if(x>='A'&&x<='Z')x=(char)(x+32);if(y>='A'&&y<='Z')y=(char)(y+32);if(x!=y)return 0;++a;++b;}return *a==*b;
}
static int starts_ci(const char *a,const char *b){
    while(*b){char x=*a++,y=*b++;if(x>='A'&&x<='Z')x=(char)(x+32);if(y>='A'&&y<='Z')y=(char)(y+32);if(x!=y)return 0;}return 1;
}
static vally_u32 text_length(const char *s){vally_u32 n=0;while(s[n])++n;return n;}
static int append_char(char *out,vally_u32 *n,vally_u32 cap,char c){
    if(*n+1>=cap)return 0;out[(*n)++]=c;out[*n]=0;return 1;
}
static int url_parse(const char *url,char *host,vally_u32 hcap,char *path,vally_u32 pcap){
    static const char scheme[]="https://";
    if(!url||!starts_ci(url,scheme))return 0;
    const char *p=url+sizeof(scheme)-1;vally_u32 h=0;
    while(*p&&*p!='/'&&*p!='?'&&*p!='#'){
        if(*p==':'||*p=='@'||(unsigned char)*p<33||(unsigned char)*p>126||h+1>=hcap)return 0;
        host[h++]=*p++;
    }
    if(!h)return 0;host[h]=0;vally_u32 n=0;
    if(*p=='/' ){while(*p&&*p!='#'){if((unsigned char)*p<32||n+1>=pcap)return 0;path[n++]=*p++;}}
    else if(*p=='?'){path[n++]='/';while(*p&&*p!='#'){if((unsigned char)*p<32||n+1>=pcap)return 0;path[n++]=*p++;}}
    else path[n++]='/';
    path[n]=0;return 1;
}
static int parse_ipv4(const char *s,vally_u32 *address){
    vally_u32 values[4]={0},part=0,count=0,digits=0;
    for(vally_u32 i=0;;++i){char c=s[i];
        if(c>='0'&&c<='9'){part=part*10U+(vally_u32)(c-'0');if(part>255)return 0;++digits;}
        else if(c=='.'||c==0){if(!digits||count>=4)return 0;values[count++]=part;part=digits=0;if(!c)break;}
        else return 0;
    }
    if(count!=4)return 0;*address=(values[0]<<24)|(values[1]<<16)|(values[2]<<8)|values[3];return 1;
}
static int find_header_end(const unsigned char *p,vally_u32 n,vally_u32 *at){
    for(vally_u32 i=0;i+3<n;++i)if(p[i]=='\r'&&p[i+1]=='\n'&&p[i+2]=='\r'&&p[i+3]=='\n'){*at=i+4;return 1;}return 0;
}
static vally_u32 parse_decimal(const unsigned char *p,vally_u32 n,int *ok){
    vally_u32 v=0;*ok=0;if(!n)return 0;
    for(vally_u32 i=0;i<n;++i){if(p[i]<'0'||p[i]>'9'||v>(0xffffffffU-(p[i]-'0'))/10U)return 0;v=v*10U+(p[i]-'0');}*ok=1;return v;
}
static int decode_chunked(const unsigned char *src,vally_u32 n,vally_u32 *outlen,int allow_partial){
    vally_u32 i=0,o=0;
    while(i<n){
        vally_u32 size=0,digits=0;
        while(i<n&&src[i]!='\r'&&src[i]!=';'){
            unsigned char c=src[i++];vally_u32 v=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:16;
            if(v>15||size>(0xffffffffU-v)/16U)return 0;size=size*16U+v;++digits;
        }
        if(!digits){if(allow_partial&&i==n){*outlen=o;return 2;}return 0;}
        if(i<n&&src[i]==';'){while(i<n&&src[i]!='\r')++i;}
        if(i+1>=n||src[i]!='\r'||src[i+1]!='\n'){
            if(allow_partial){*outlen=o;return 2;}return 0;
        }
        i+=2;
        if(!size){*outlen=o;return 1;}
        vally_u32 available=n-i,room=sizeof(body)-o;
        if(size>available||size>room){
            if(!allow_partial)return 0;
            vally_u32 take=available<size?available:size;if(take>room)take=room;
            for(vally_u32 j=0;j<take;++j)body[o++]=src[i+j];
            *outlen=o;return 2;
        }
        for(vally_u32 j=0;j<size;++j)body[o++]=src[i+j];i+=size;
        if(i+1>=n||src[i]!='\r'||src[i+1]!='\n'){
            if(allow_partial){*outlen=o;return 2;}return 0;
        }
        i+=2;
    }
    if(allow_partial){*outlen=o;return 2;}
    return 0;
}
static int read_response(const char *host,const char *path,vally_u32 *status,
                         unsigned char **payload,vally_u32 *payload_len,int *clean,vally_u32 *header_length){
    vally_u32 ip=0;response_truncated=0;
    if(!parse_ipv4(host,&ip)&&!network_dns_resolve(host,&ip)){copy_string(status_text,"DNS LOOKUP FAILED",sizeof(status_text));log_web_event("DNS_FAIL",host,0,0,0);return 0;}
    log_web_event("DNS_OK",host,ip,0,0);
    vally_u32 length=0;int result=tls_https_get(ip,host,path,response,sizeof(response),&length);
    if(!result){
        vally_u32 failure=tls_last_status();
        static const char *messages[]={"HTTPS RESPONSE EMPTY","TCP CONNECT FAILED","UEFI CLOCK INVALID","TLS HANDSHAKE FAILED","HTTPS SEND FAILED","TLS CLOSED BEFORE HTTP RESPONSE","TLS RECEIVE FAILED","TLS RESPONSE INCOMPLETE","HTTPS TIMEOUT - SITE DID NOT RESPOND","HTTPS CANCELLED - PRESS ESC TO CLOSE"};
        if(failure==TLS_STATUS_WRITE&&tls_last_certificate_date_error())
            copy_string(status_text,"TLS CERTIFICATE DATE INVALID - CHECK UEFI CLOCK",sizeof(status_text));
        else copy_string(status_text,failure<sizeof(messages)/sizeof(messages[0])?messages[failure]:"HTTPS FAILED",sizeof(status_text));
        log_web_event("TLS_TCP_FAIL",host,ip,failure,length);return 0;
    }
    if(!find_header_end(response,length,payload_len)){copy_string(status_text,"HTTP RESPONSE HEADER INVALID",sizeof(status_text));log_web_event("HTTP_HEADER_FAIL",host,ip,(vally_u32)result,length);return 0;}
    vally_u32 header_end=*payload_len;if(header_length)*header_length=header_end;*status=0;vally_u32 content_length=0;int have_length=0,chunked=0;
    if(length<12||response[0]!='H'||response[1]!='T'||response[2]!='T'||response[3]!='P')return 0;
    vally_u32 p=9;while(p<length&&response[p]>='0'&&response[p]<='9'){*status=*status*10U+(response[p++]-'0');}
    vally_u32 line=0;while(line+1<header_end&&!(response[line]=='\r'&&response[line+1]=='\n'))++line;
    p=line+2;
    while(p+1<header_end){
        vally_u32 end=p;while(end+1<header_end&&!(response[end]=='\r'&&response[end+1]=='\n'))++end;
        if(end==p)break;
        vally_u32 colon=p;while(colon<end&&response[colon]!=':')++colon;
        if(colon<end){
            vally_u32 value=colon+1;while(value<end&&(response[value]==' '||response[value]=='\t'))++value;
            vally_u32 keylen=colon-p,vlen=end-value;
            if(keylen==14&&starts_ci((const char *)response+p,"Content-Length")){
                if(have_length)return 0;
                int ok=0;content_length=parse_decimal(response+value,vlen,&ok);if(!ok)return 0;have_length=1;
            }else if(keylen==17&&starts_ci((const char *)response+p,"Transfer-Encoding")&&starts_ci((const char *)response+value,"chunked"))chunked=1;
            else if(keylen==16&&starts_ci((const char *)response+p,"Content-Encoding")&&!starts_ci((const char *)response+value,"identity"))return 0;
        }
        p=end+2;
    }
    if(chunked&&have_length){copy_string(status_text,"AMBIGUOUS HTTP FRAMING",sizeof(status_text));log_web_event("HTTP_FRAMING_REJECT",host,ip,*status,length);return 0;}
    vally_u32 raw_len=length-header_end;
    if(chunked){
        int chunk_result=decode_chunked(response+header_end,raw_len,payload_len,result==2&&length==sizeof(response));
        if(!chunk_result)return 0;
        if(chunk_result==2){response_truncated=1;*clean=0;log_web_event("HTTP_CHUNKED_TRUNCATED",host,ip,*status,*payload_len);}
        *payload=body;
    }
    else{if(raw_len>sizeof(body))return 0;for(vally_u32 i=0;i<raw_len;++i)body[i]=response[header_end+i];*payload_len=raw_len;*payload=body;}
    *clean=result==1;
    if(have_length&&*payload_len!=content_length){
        if(result!=2||length!=sizeof(response)||content_length<*payload_len){copy_string(status_text,"HTTP BODY INCOMPLETE",sizeof(status_text));log_web_event("HTTP_LENGTH_MISMATCH",host,ip,content_length,*payload_len);return 0;}
        *clean=0;response_truncated=1;log_web_event("HTTP_BODY_TRUNCATED",host,ip,content_length,*payload_len);
    }
    if(!have_length&&!chunked&&!*clean){copy_string(status_text,"HTTP CONNECTION ENDED EARLY",sizeof(status_text));log_web_event("HTTP_INCOMPLETE",host,ip,*status,*payload_len);return 0;}
    copy_string(status_text,"HTTP RESPONSE RECEIVED",sizeof(status_text));log_web_event("HTTP_RESPONSE",host,ip,*status,*payload_len);
    return 1;
}
static int resolve_link(const char *base,const char *href,char *out,vally_u32 cap){
    if(starts_ci(href,"https://duckduckgo.com/l/?uddg="))return resolve_link(base,href+6,out,cap);
    if(starts_ci(href,"https://")){if(text_length(href)>=cap)return 0;copy_string(out,href,cap);return 1;}
    /* Decode DuckDuckGo's result redirect without sending the browser through it. */
    if(starts_ci(href,"//duckduckgo.com/l/?uddg=")||
       (starts_ci(href,"/l/?uddg=")&&starts_ci(base,"https://lite.duckduckgo.com/"))){
        const char *p=href+(href[1]=='/'?25:9);vally_u32 n=0;
        while(*p&&*p!='&'){
            unsigned char c=(unsigned char)*p++;
            if(c=='%'){
                unsigned v=0;
                for(int j=0;j<2;++j){
                    char h=*p;if(!h)return 0;++p;
                    unsigned d=h>='0'&&h<='9'?(unsigned)(h-'0'):h>='a'&&h<='f'?(unsigned)(h-'a'+10):h>='A'&&h<='F'?(unsigned)(h-'A'+10):16;
                    if(d>15)return 0;v=v*16+d;
                }
                c=(unsigned char)v;
            }
            if(c<33||c>126||!append_char(out,&n,cap,(char)c))return 0;
        }
        return starts_ci(out,"https://");
    }
    if(href[0]=='/'&&href[1]=='/'){
        vally_u32 n=0;static const char prefix[]="https:";
        for(vally_u32 i=0;i<sizeof(prefix)-1;++i)if(!append_char(out,&n,cap,prefix[i]))return 0;
        for(vally_u32 i=0;href[i]&&href[i]!='#';++i)if(!append_char(out,&n,cap,href[i]))return 0;
        return 1;
    }
    if(starts_ci(href,"http://")||!href[0]||href[0]=='#'||href[0]=='\\')return 0;
    for(vally_u32 i=0;href[i]&&href[i]!='/';++i)if(href[i]==':')return 0;
    char host[WEB_HOST_CAP],path[WEB_PATH_CAP];if(!url_parse(base,host,sizeof(host),path,sizeof(path)))return 0;
    vally_u32 n=0;static const char prefix[]="https://";
    for(vally_u32 i=0;i<sizeof(prefix)-1;++i)if(!append_char(out,&n,cap,prefix[i]))return 0;
    for(vally_u32 i=0;host[i];++i)if(!append_char(out,&n,cap,host[i]))return 0;
    if(href[0]=='/'){for(vally_u32 i=0;href[i]&&href[i]!='#';++i)if(!append_char(out,&n,cap,href[i]))return 0;return 1;}
    if(href[0]=='?'){
        for(vally_u32 i=0;path[i]&&path[i]!='?';++i)if(!append_char(out,&n,cap,path[i]))return 0;
        for(vally_u32 i=0;href[i]&&href[i]!='#';++i)if(!append_char(out,&n,cap,href[i]))return 0;
        return 1;
    }
    vally_u32 dir=0;for(vally_u32 i=0;path[i];++i)if(path[i]=='/')dir=i+1;
    for(vally_u32 i=0;i<dir;++i)if(!append_char(out,&n,cap,path[i]))return 0;
    for(vally_u32 i=0;href[i]&&href[i]!='#';++i)if(!append_char(out,&n,cap,href[i]))return 0;
    return 1;
}
static int tag_is(const char *tag,const char *name){
    vally_u32 i=0;while(tag[i]==' '||tag[i]=='\t'||tag[i]=='/')++i;
    for(vally_u32 j=0;name[j];++j){char c=tag[i+j];if(c>='A'&&c<='Z')c=(char)(c+32);if(c!=name[j])return 0;}
    char c=tag[i+text_length(name)];return !c||c=='/'||c==' '||c=='\t';
}
static int get_href(const char *tag,char *out,vally_u32 cap){
    vally_u32 i=0;
    while(tag[i]&&tag[i]!=' '&&tag[i]!='\t')++i;
    while(tag[i]){
        while(tag[i]==' '||tag[i]=='\t'||tag[i]=='/')++i;
        vally_u32 start=i;
        while(tag[i]&&tag[i]!='='&&tag[i]!=' '&&tag[i]!='\t'&&tag[i]!='/')++i;
        vally_u32 n=i-start;
        if(!n){if(tag[i])++i;continue;}
        while(tag[i]==' '||tag[i]=='\t')++i;
        if(tag[i]!='=')continue;
        ++i;while(tag[i]==' '||tag[i]=='\t')++i;
        char quote=0;if(tag[i]=='\''||tag[i]=='"')quote=tag[i++];
        vally_u32 begin=i;
        while(tag[i]&&(quote?tag[i]!=quote:(tag[i]!=' '&&tag[i]!='\t'&&tag[i]!='>')))++i;
        vally_u32 len=i-begin;
        if(n==4&&(tag[start]=='h'||tag[start]=='H')){
            char key[5]={tag[start],tag[start+1],tag[start+2],tag[start+3],0};
            if(equal_ci(key,"href")){
                if(!len||len>=cap)return 0;
                vally_u32 j=0;
                for(vally_u32 k=0;k<len;++k){
                    if(k+4<len&&tag[begin+k]=='&'&&tag[begin+k+1]=='a'&&
                       tag[begin+k+2]=='m'&&tag[begin+k+3]=='p'&&tag[begin+k+4]==';'){
                        out[j++]='&';k+=4;
                    }else out[j++]=tag[begin+k];
                }
                out[j]=0;return 1;
            }
        }
        if(quote&&tag[i])++i;
    }
    return 0;
}
static int add_link(const char *href,const char *base){
    if(link_count>=WEB_LINK_LIMIT)return 0;
    char resolved[WEB_URL_CAP];if(!resolve_link(base,href,resolved,sizeof(resolved)))return 0;
    copy_string(links[link_count],resolved,sizeof(links[link_count]));++link_count;return 1;
}
static char display_codepoint(unsigned v){
    if(v>=32&&v<=126)return (char)v;
    if(v==160)return ' ';
    if(v>=0xc0&&v<=0xc5)return 'A';if(v>=0xe0&&v<=0xe5)return 'a';
    if(v>=0xc8&&v<=0xcb)return 'E';if(v>=0xe8&&v<=0xeb)return 'e';
    if(v>=0xcc&&v<=0xcf)return 'I';if(v>=0xec&&v<=0xef)return 'i';
    if(v>=0xd2&&v<=0xd6)return 'O';if(v>=0xf2&&v<=0xf6)return 'o';
    if(v>=0xd9&&v<=0xdc)return 'U';if(v>=0xf9&&v<=0xfc)return 'u';
    if(v==0x2018||v==0x2019)return '\'';
    if(v==0x201c||v==0x201d)return '"';
    if(v==0x2013||v==0x2014)return '-';
    return '?';
}
static int entity(const unsigned char *p,vally_u32 available,char *out,vally_u32 *consumed){
    vally_u32 n=0;while(n<available&&n<12&&p[n]!=';')++n;
    if(n>=available||n>=12||p[n]!=';')return 0;
    if(n==3&&p[0]=='a'&&p[1]=='m'&&p[2]=='p')*out='&';
    else if(n==2&&p[0]=='l'&&p[1]=='t')*out='<';
    else if(n==2&&p[0]=='g'&&p[1]=='t')*out='>';
    else if(n==4&&p[0]=='q'&&p[1]=='u'&&p[2]=='o'&&p[3]=='t')*out='"';
    else if(n==4&&p[0]=='n'&&p[1]=='b'&&p[2]=='s'&&p[3]=='p')*out=' ';
    else if(n==4&&p[0]=='a'&&p[1]=='p'&&p[2]=='o'&&p[3]=='s')*out='\'';
    else if(n>1&&p[0]=='#'){
        unsigned value=0,base=10,i=1;if(i<n&&(p[i]=='x'||p[i]=='X')){base=16;++i;}
        if(i==n)return 0;
        for(;i<n;++i){
            unsigned d=p[i]>='0'&&p[i]<='9'?p[i]-'0':p[i]>='a'&&p[i]<='f'?p[i]-'a'+10:p[i]>='A'&&p[i]<='F'?p[i]-'A'+10:16;
            if(d>=base||value>0x10ffffU/base)return 0;value=value*base+d;
        }
        *out=display_codepoint(value);
    }else return 0;
    *consumed=n+1;return 1;
}
static void html_to_text(const unsigned char *html,vally_u32 length,const char *base){
    vally_u32 out=0;int in_tag=0,hidden=0,comment=0,space=0,anchor=0;char tag[512];vally_u32 tn=0;
    page_text[0]=0;link_count=0;
    for(vally_u32 i=0;i<length;++i){
        char c=(char)html[i];
        /* Script and style are raw text. Their contents can contain '<' and
           must not be interpreted as HTML tags. */
        if(hidden){
            const char *closing=hidden==1?"</script":"</style";
            vally_u32 n=text_length(closing);
            if(c=='<'&&i+n<length&&starts_ci((const char *)html+i,closing)&&
               (html[i+n]=='>'||html[i+n]==' '||html[i+n]=='\t')){
                while(i<length&&html[i]!='>')++i;
                hidden=0;
            }
            continue;
        }
        if(in_tag){
            if(c=='>'){
                tag[tn]=0;
                if(tn>=3&&tag[0]=='!'&&tag[1]=='-'&&tag[2]=='-')comment=0;
                else if(comment){if(tn>=2&&tag[tn-1]=='-'&&tag[tn-2]=='-')comment=0;}
                else if(tag_is(tag,"script")&&tag[0]!='/')hidden=1;
                else if(tag_is(tag,"style")&&tag[0]!='/')hidden=2;
                else if(tag[0]=='/'&&((hidden==1&&tag_is(tag,"script"))||(hidden==2&&tag_is(tag,"style"))))hidden=0;
                else if(!hidden&&tag_is(tag,"a")&&tag[0]!='/'){
                    char href[WEB_URL_CAP];anchor=get_href(tag,href,sizeof(href))&&add_link(href,base);
                    if(anchor)link_start[link_count-1]=link_end[link_count-1]=out;
                }
                else if(!hidden&&tag_is(tag,"a")&&tag[0]=='/'&&anchor){
                    vally_u32 num=link_count;append_char(page_text,&out,sizeof(page_text),' ');
                    append_char(page_text,&out,sizeof(page_text),'[');
                    if(num>=10)append_char(page_text,&out,sizeof(page_text),(char)('0'+num/10));
                    append_char(page_text,&out,sizeof(page_text),(char)('0'+num%10));
                    append_char(page_text,&out,sizeof(page_text),']');link_end[num-1]=out;anchor=0;
                }
                else if(!hidden&&(tag_is(tag,"br")||tag_is(tag,"p")||tag_is(tag,"div")||tag_is(tag,"li")||tag_is(tag,"h1")||tag_is(tag,"h2")||tag_is(tag,"h3")||tag_is(tag,"tr"))){if(out&&page_text[out-1]!='\n')append_char(page_text,&out,sizeof(page_text),'\n');}
                in_tag=0;tn=0;
            }else if(tn+1<sizeof(tag))tag[tn++]=c;
            continue;
        }
        if(comment){if(c=='-'&&i+2<length&&html[i+1]=='-'&&html[i+2]=='>'){comment=0;i+=2;}continue;}
        if(c=='<'){in_tag=1;tn=0;continue;}
        if(c=='&'){vally_u32 used=0;char decoded;
            if(entity(html+i+1,length-i-1,&decoded,&used)){c=decoded;i+=used;}
        }else if((unsigned char)c>=0xc0){
            unsigned char lead=(unsigned char)c;unsigned bytes=lead<0xe0?1:lead<0xf0?2:3;
            unsigned value=lead&(bytes==1?31:bytes==2?15:7);int valid=1;
            if(bytes>length-i-1)valid=0;
            for(unsigned k=1;valid&&k<=bytes;++k)if((html[i+k]&0xc0)!=0x80)valid=0;else value=(value<<6)|(html[i+k]&63);
            if(valid){i+=bytes;c=display_codepoint(value);}else c='?';
        }else if((unsigned char)c>=0x80)c='?';
        if(c=='\r')continue;
        if(c=='\n'||c=='\t'||c==' '){space=1;continue;}
        if(space&&out&&page_text[out-1]!='\n')append_char(page_text,&out,sizeof(page_text),' ');
        space=0;
        if((unsigned char)c>=32||c=='\n')append_char(page_text,&out,sizeof(page_text),c);
    }
    if(!out)copy_string(page_text,"(pagina senza testo)",sizeof(page_text));
}
static int fetch_url(const char *url,char *final_url){
    char working[WEB_URL_CAP];
    final_url[0]=0;
    response_truncated=0;
    if(!url||!url[0]){log_web_event("URL_EMPTY","",0,0,0);return 0;}
    if(starts_ci(url,"https://"))copy_string(working,url,sizeof(working));
    else if(starts_ci(url,"http://")){
        const char *host=url+7;copy_string(working,"https://",sizeof(working));copy_string(working+8,host,sizeof(working)-8);
    }else{
        int looks_like_host=0,has_space=0;
        for(vally_u32 i=0;url[i];++i){if(url[i]=='.'||url[i]=='/'||url[i]==':')looks_like_host=1;if(url[i]==' ')has_space=1;}
        if(!looks_like_host||has_space){
            static const char search_prefix[]="https://lite.duckduckgo.com/lite/?q=";
            static const char hex[]="0123456789ABCDEF";
            vally_u32 n=0;
            for(vally_u32 i=0;i<sizeof(search_prefix)-1;++i)if(!append_char(working,&n,sizeof(working),search_prefix[i]))return 0;
            for(vally_u32 i=0;url[i];++i){
                unsigned char c=(unsigned char)url[i];
                if(c==' '){if(!append_char(working,&n,sizeof(working),'+'))return 0;}
                else if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='~'){
                    if(!append_char(working,&n,sizeof(working),(char)c))return 0;
                }else if(!append_char(working,&n,sizeof(working),'%')||
                         !append_char(working,&n,sizeof(working),hex[c>>4])||
                         !append_char(working,&n,sizeof(working),hex[c&15]))return 0;
            }
        }else{
            copy_string(working,"https://",sizeof(working));
            copy_string(working+8,url,sizeof(working)-8);
        }
    }
    for(vally_u32 redirects=0;redirects<=4;++redirects){
        char host[WEB_HOST_CAP],path[WEB_PATH_CAP];if(!url_parse(working,host,sizeof(host),path,sizeof(path))){log_web_event("URL_REJECT",working,0,0,0);return 0;}
        copy_string(final_url,working,WEB_URL_CAP);
        vally_u32 response_len=0,status=0,payload_len=0;unsigned char *payload=0;int clean=0;
        if(!read_response(host,path,&status,&payload,&payload_len,&clean,&response_len))return 0;
        if(status>=300&&status<400){
            char location[WEB_URL_CAP]={0};vally_u32 pos=0;
            while(pos+1<response_len&&!(response[pos]=='\r'&&response[pos+1]=='\n'))++pos;pos+=2;
            vally_u32 header_end=response_len;
            while(pos+1<header_end){
                vally_u32 end=pos;while(end+1<header_end&&!(response[end]=='\r'&&response[end+1]=='\n'))++end;
                if(end-pos>=9&&starts_ci((char *)response+pos,"Location:")){
                    vally_u32 v=pos+9;while(v<end&&(response[v]==' '||response[v]=='\t'))++v;
                    vally_u32 n=end-v;if(n>=sizeof(location))return 0;for(vally_u32 j=0;j<n;++j)location[j]=(char)response[v+j];location[n]=0;break;
                }pos=end+2;
            }
            char redirected[WEB_URL_CAP];if(!location[0]||!resolve_link(working,location,redirected,sizeof(redirected))){
                copy_string(status_text,"INVALID OR UNSUPPORTED REDIRECT",sizeof(status_text));return 0;
            }
            copy_string(working,redirected,sizeof(working));continue;
        }
        if(status<200||status>=300){copy_string(status_text,"HTTP STATUS ERROR",sizeof(status_text));log_web_event("HTTP_STATUS_FAIL",host,0,status,payload_len);return 0;}
        html_to_text(payload,payload_len,working);
        log_web_event("PAGE_OK",host,0,status,payload_len);
        copy_string(final_url,working,WEB_URL_CAP);return 1;
    }
    copy_string(status_text,"TOO MANY REDIRECTS",sizeof(status_text));return 0;
}
int web_is_iso_url(const char *url){
    if(!url)return 0;
    vally_u32 n=0;while(url[n]&&url[n]!='?'&&url[n]!='#')++n;
    return n>=4&&starts_ci(url+n-4,".iso");
}
/* Download a bounded ISO image into owned pages. Only complete, recognizable
   ISO 9660 images are written. Redirects use the same HTTPS policy as browsing. */
int web_download_iso(const char *url){
    enum { CAP=16*1024*1024, HEADER_ALLOWANCE=65536 };
    const vally_u64 pages=(CAP+HEADER_ALLOWANCE)/4096;
    char working[WEB_URL_CAP];copy_string(working,url,sizeof(working));
    copy_string(status_text,"DOWNLOADING ISO",sizeof(status_text));
    if(!starts_ci(working,"https://")||!fs_is_disk_backed()){
        copy_string(status_text,"ISO NEEDS HTTPS AND DISK STORAGE",sizeof(status_text));return 0;
    }
    vally_u64 allocation=memory_alloc_pages(pages);
    if(!allocation){copy_string(status_text,"NOT ENOUGH MEMORY FOR ISO",sizeof(status_text));return 0;}
    unsigned char *data=(unsigned char *)allocation;int ok=0;
    for(unsigned redirects=0;redirects<5;++redirects){
        char host[WEB_HOST_CAP],path[WEB_PATH_CAP];vally_u32 length=0,header=0;
        if(!url_parse(working,host,sizeof(host),path,sizeof(path)))break;
        vally_u32 ip=0;
        if(!parse_ipv4(host,&ip)&&!network_dns_resolve(host,&ip)){
            copy_string(status_text,"ISO DNS LOOKUP FAILED",sizeof(status_text));break;
        }
        int result=tls_https_get(ip,host,path,data,CAP+HEADER_ALLOWANCE,&length);
        if(!result||!find_header_end(data,length,&header)||header>HEADER_ALLOWANCE||length<12){
            copy_string(status_text,"ISO HTTPS DOWNLOAD FAILED",sizeof(status_text));break;
        }
        vally_u32 code=0;for(unsigned i=9;i<12;++i)if(data[i]>='0'&&data[i]<='9')code=code*10+data[i]-'0';
        vally_u32 pos=0,expected=0;int have_length=0,chunked=0;
        char location[WEB_URL_CAP]={0};
        while(pos+1<header){
            vally_u32 end=pos;while(end+1<header&&!(data[end]=='\r'&&data[end+1]=='\n'))++end;
            if(end==pos)break;
            if(end-pos>=9&&starts_ci((const char *)data+pos,"Location:")){
                vally_u32 a=pos+9;while(a<end&&data[a]==' ')++a;
                if(end-a>=sizeof(location))break;
                for(vally_u32 i=0;i<end-a;++i)location[i]=(char)data[a+i];
            }else if(end-pos>=15&&starts_ci((const char *)data+pos,"Content-Length:")){
                vally_u32 a=pos+15;while(a<end&&data[a]==' ')++a;
                int valid=0;expected=parse_decimal(data+a,end-a,&valid);have_length=valid;
            }else if(end-pos>=18&&starts_ci((const char *)data+pos,"Transfer-Encoding:"))chunked=1;
            pos=end+2;
        }
        if(code>=300&&code<400){
            char next[WEB_URL_CAP];if(!location[0]||!resolve_link(working,location,next,sizeof(next)))break;
            copy_string(working,next,sizeof(working));continue;
        }
        vally_u32 size=length-header;
        if(code!=200||chunked||size>CAP||(have_length?size!=expected:result!=1)){
            copy_string(status_text,"ISO RESPONSE INCOMPLETE OR CHUNKED",sizeof(status_text));break;
        }
        static const char magic[]="CD001";int valid=size>32774&&data[header+32768]==1;
        for(unsigned i=0;valid&&i<5;++i)if(data[header+32769+i]!=(unsigned char)magic[i])valid=0;
        if(!valid){copy_string(status_text,"NOT AN ISO 9660 IMAGE",sizeof(status_text));break;}
        if(size>fs_max_file_size()){copy_string(status_text,"ISO EXCEEDS STORAGE FORMAT LIMIT",sizeof(status_text));break;}
        for(vally_u32 i=0;i<size;++i){
            if(!(i&65535U)&&web_worker_checkpoint()){
                copy_string(status_text,"ISO DOWNLOAD CANCELLED",sizeof(status_text));goto finished;
            }
            data[i]=data[header+i];
        }
        vally_fs_entry entries[32];vally_u32 count=fs_list("DOCUMENTS",entries,32);
        char name[12]="ISO000.ISO";
        int free_name=0;
        for(unsigned n=0;n<1000&&!free_name;++n){
            name[3]=(char)('0'+n/100);name[4]=(char)('0'+n/10%10);name[5]=(char)('0'+n%10);
            free_name=1;for(vally_u32 i=0;i<count;++i)if(equal_ci(entries[i].name,name))free_name=0;
        }
        if(free_name&&fs_write("DOCUMENTS",name,(const char *)data,size)==size){
            copy_string(status_text,"ISO SAVED IN DOCUMENTS",sizeof(status_text));ok=1;
        }else copy_string(status_text,"ISO STORAGE FAILED",sizeof(status_text));
        break;
    }
finished:
    memory_free_pages(allocation,pages);return ok;
}
int web_fetch_binary(const char *url,unsigned char *data,vally_u32 capacity,vally_u32 *out_size){
    enum { HEADER_ALLOWANCE=65536 };
    char working[WEB_URL_CAP];
    if(!url||!data||!out_size||!starts_ci(url,"https://")){copy_string(status_text,"UPDATE NEEDS HTTPS",sizeof(status_text));return 0;}
    copy_string(working,url,sizeof(working));
    for(unsigned redirects=0;redirects<5;++redirects){
        char host[WEB_HOST_CAP],path[WEB_PATH_CAP];vally_u32 length=0,header=0,ip=0;
        if(!url_parse(working,host,sizeof(host),path,sizeof(path)))break;
        if(!parse_ipv4(host,&ip)&&!network_dns_resolve(host,&ip)){
            copy_string(status_text,"DNS LOOKUP FAILED - CHECK NETWORK",sizeof(status_text));return 0;
        }
        int result=tls_https_get(ip,host,path,data,capacity+HEADER_ALLOWANCE,&length);
        if(web_worker_checkpoint()){copy_string(status_text,"CANCELLED",sizeof(status_text));return 0;}
        if(!result||!find_header_end(data,length,&header)||header>HEADER_ALLOWANCE||length<12){
            copy_string(status_text,"HTTPS DOWNLOAD FAILED",sizeof(status_text));return 0;
        }
        vally_u32 code=0;for(unsigned i=9;i<12;++i)if(data[i]>='0'&&data[i]<='9')code=code*10+data[i]-'0';
        vally_u32 pos=0,expected=0;int have_length=0,chunked=0;
        char location[WEB_URL_CAP]={0};
        while(pos+1<header){
            vally_u32 end=pos;while(end+1<header&&!(data[end]=='\r'&&data[end+1]=='\n'))++end;
            if(end==pos)break;
            if(end-pos>=9&&starts_ci((const char *)data+pos,"Location:")){
                vally_u32 a=pos+9;while(a<end&&data[a]==' ')++a;
                if(end-a>=sizeof(location))break;
                for(vally_u32 i=0;i<end-a;++i)location[i]=(char)data[a+i];
            }else if(end-pos>=15&&starts_ci((const char *)data+pos,"Content-Length:")){
                vally_u32 a=pos+15;while(a<end&&data[a]==' ')++a;
                int valid=0;expected=parse_decimal(data+a,end-a,&valid);have_length=valid;
            }else if(end-pos>=18&&starts_ci((const char *)data+pos,"Transfer-Encoding:"))chunked=1;
            pos=end+2;
        }
        if(code>=300&&code<400){
            char next[WEB_URL_CAP];if(!location[0]||!resolve_link(working,location,next,sizeof(next)))break;
            copy_string(working,next,sizeof(working));continue;
        }
        if(code==404){copy_string(status_text,"NO UPDATE PUBLISHED FOR THIS CHANNEL",sizeof(status_text));return 0;}
        vally_u32 size=length-header;
        if(code!=200||chunked||size>capacity||(have_length?size!=expected:result!=1)){
            copy_string(status_text,"UPDATE RESPONSE INCOMPLETE OR TOO LARGE",sizeof(status_text));return 0;
        }
        for(vally_u32 i=0;i<size;++i){
            if(!(i&65535U)&&web_worker_checkpoint()){copy_string(status_text,"CANCELLED",sizeof(status_text));return 0;}
            data[i]=data[header+i];
        }
        *out_size=size;return 1;
    }
    copy_string(status_text,"TOO MANY REDIRECTS",sizeof(status_text));return 0;
}
/* A failed navigation must never leave the previous document under a new URL. */
static void show_load_error(void){
    if(equal_ci(status_text,"CONNECTING HTTPS"))copy_string(status_text,"HTTPS LOAD FAILED",sizeof(status_text));
    link_count=0;page_text[0]=0;
    vally_u32 n=0;
    n=log_text(page_text,n,sizeof(page_text),"PAGE COULD NOT BE LOADED\n\n");
    n=log_text(page_text,n,sizeof(page_text),status_text);
    (void)log_text(page_text,n,sizeof(page_text),"\n\nUse Left to return or edit the address and retry.");
}
int web_navigate(const char *url){
    char final_url[WEB_URL_CAP];copy_string(status_text,"CONNECTING HTTPS",sizeof(status_text));
    int loaded=fetch_url(url,final_url);
    if(!final_url[0]){
        copy_string(current_url,url?url:"",sizeof(current_url));show_load_error();return 0;
    }
    copy_string(current_url,final_url,sizeof(current_url));
    if(loaded)copy_string(status_text,response_truncated?"SECURE HTTPS - PAGE PARTIAL":"SECURE HTTPS",sizeof(status_text));
    else show_load_error();
    if(history_count&&history_pos+1<history_count)history_count=history_pos+1;
    if(history_count==WEB_HISTORY_LIMIT){for(vally_u32 i=1;i<history_count;++i)copy_string(history[i-1],history[i],sizeof(history[i-1]));--history_count;}
    copy_string(history[history_count],current_url,sizeof(history[history_count]));history_pos=history_count++;
    return loaded;
}
static int history_go(int delta){
    if((delta<0&&history_pos==0)||(delta>0&&history_pos+1>=history_count))return 0;
    vally_u32 next=(vally_u32)((int)history_pos+delta);
    char target[WEB_URL_CAP];copy_string(target,history[next],sizeof(target));char final_url[WEB_URL_CAP];
    copy_string(status_text,"CONNECTING HTTPS",sizeof(status_text));
    int loaded=fetch_url(target,final_url);
    history_pos=next;
    copy_string(current_url,final_url[0]?final_url:target,sizeof(current_url));
    if(!loaded)show_load_error();
    else copy_string(status_text,response_truncated?"SECURE HTTPS - PAGE PARTIAL":"SECURE HTTPS",sizeof(status_text));
    return loaded;
}
int web_back(void){return history_go(-1);}
int web_forward(void){return history_go(1);}
int web_reload(void){
    if(!current_url[0])return 0;
    char final_url[WEB_URL_CAP];copy_string(status_text,"CONNECTING HTTPS",sizeof(status_text));
    if(!fetch_url(current_url,final_url)){show_load_error();return 0;}
    copy_string(current_url,final_url,sizeof(current_url));
    copy_string(status_text,response_truncated?"SECURE HTTPS - PAGE PARTIAL":"SECURE HTTPS",sizeof(status_text));return 1;
}
const char *web_current_url(void){return current_url;}
const char *web_page_text(void){return page_text;}
vally_u32 web_page_text_length(void){return text_length(page_text);}
const char *web_status(void){return status_text;}
vally_u32 web_link_count(void){return link_count;}
const char *web_link_url(vally_u32 index){return index<link_count?links[index]:0;}
const char *web_link_at_offset(vally_u32 offset){
    for(vally_u32 i=0;i<link_count;++i)
        if(link_end[i]>link_start[i]&&offset>=link_start[i]&&offset<link_end[i])return links[i];
    return 0;
}

void web_reset(void){
    response[0]=0;body[0]=0;page_text[0]=0;status_text[0]=0;current_url[0]=0;
    for(vally_u32 i=0;i<WEB_LINK_LIMIT;++i){links[i][0]=0;link_start[i]=link_end[i]=0;}
    for(vally_u32 i=0;i<WEB_HISTORY_LIMIT;++i)history[i][0]=0;
    link_count=history_count=history_pos=0;response_truncated=0;
    copy_string(status_text,"NEW TAB",sizeof(status_text));
}
