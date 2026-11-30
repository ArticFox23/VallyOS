#include "github_logs.h"
#include "fs.h"
#include "tls.h"
#include "network.h"
#include "interrupts.h"

extern int efi_get_time(vally_system_time *time);

#define LOG_PART_CAP 4096U
#define LOG_SNAPSHOT_CAP (LOG_PART_CAP*2U+32U)
#define LOG_JSON_CAP 11264U

static char github_token[128];
static char log_path[192];
static unsigned char snapshot[LOG_SNAPSHOT_CAP];
static char json_body[LOG_JSON_CAP];
static char response[2048];

static vally_u32 text_size(const char *s){vally_u32 n=0;while(s[n])++n;return n;}
static int append_text(char *out,vally_u32 *used,vally_u32 cap,const char *s){
    for(vally_u32 i=0;s[i];++i){if(*used+1>=cap)return 0;out[(*used)++]=s[i];}
    out[*used]=0;return 1;
}
static int append_number(char *out,vally_u32 *used,vally_u32 cap,vally_u64 value){
    char digits[20];vally_u32 n=0;
    do{digits[n++]=(char)('0'+value%10U);value/=10U;}while(value&&n<sizeof(digits));
    while(n){if(*used+1>=cap)return 0;out[(*used)++]=digits[--n];}
    out[*used]=0;return 1;
}
static int token_character(char c){
    return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-';
}
int github_logs_set_token(const char *token){
    if(!token)return 0;
    if(token[0]=='O'&&token[1]=='F'&&token[2]=='F'&&!token[3]){
        for(vally_u32 i=0;i<sizeof(github_token);++i)github_token[i]=0;
        return 1;
    }
    vally_u32 n=text_size(token);
    if(n<20||n>=sizeof(github_token))return 0;
    for(vally_u32 i=0;i<n;++i)if(!token_character(token[i]))return 0;
    for(vally_u32 i=0;i<n;++i)github_token[i]=token[i];
    github_token[n]=0;return 1;
}
int github_logs_configured(void){return github_token[0]!=0;}

static int append_base64(const unsigned char *src,vally_u32 length,vally_u32 *used){
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for(vally_u32 i=0;i<length;i+=3){
        vally_u32 remaining=length-i;
        vally_u32 v=(vally_u32)src[i]<<16;
        if(remaining>1)v|=(vally_u32)src[i+1]<<8;
        if(remaining>2)v|=src[i+2];
        char block[4]={alphabet[(v>>18)&63],alphabet[(v>>12)&63],
                       remaining>1?alphabet[(v>>6)&63]:'=',
                       remaining>2?alphabet[v&63]:'='};
        for(vally_u32 j=0;j<4;++j){if(*used+1>=sizeof(json_body))return 0;json_body[(*used)++]=block[j];}
    }
    json_body[*used]=0;return 1;
}
static int build_path(void){
    vally_system_time now={0};vally_u32 n=0;
    if(!append_text(log_path,&n,sizeof(log_path),"/repos/ArticFox23/VallyOS/contents/logs/vallyos-"))return 0;
    if(efi_get_time(&now)){
        if(!append_number(log_path,&n,sizeof(log_path),now.year))return 0;
        if(now.month<10&&!append_text(log_path,&n,sizeof(log_path),"0"))return 0;
        if(!append_number(log_path,&n,sizeof(log_path),now.month))return 0;
        if(now.day<10&&!append_text(log_path,&n,sizeof(log_path),"0"))return 0;
        if(!append_number(log_path,&n,sizeof(log_path),now.day))return 0;
        if(!append_text(log_path,&n,sizeof(log_path),"-"))return 0;
        if(now.hour<10&&!append_text(log_path,&n,sizeof(log_path),"0"))return 0;
        if(!append_number(log_path,&n,sizeof(log_path),now.hour))return 0;
        if(now.minute<10&&!append_text(log_path,&n,sizeof(log_path),"0"))return 0;
        if(!append_number(log_path,&n,sizeof(log_path),now.minute))return 0;
        if(now.second<10&&!append_text(log_path,&n,sizeof(log_path),"0"))return 0;
        if(!append_number(log_path,&n,sizeof(log_path),now.second))return 0;
    }else if(!append_number(log_path,&n,sizeof(log_path),timer_milliseconds()))return 0;
    if(!append_text(log_path,&n,sizeof(log_path),"-"))return 0;
    return append_number(log_path,&n,sizeof(log_path),timer_milliseconds())&&
           append_text(log_path,&n,sizeof(log_path),".json");
}
int github_logs_upload(void){
    if(!github_token[0])return 0;
    vally_u32 system_len=fs_read("","SYSTEM.LOG",(char *)snapshot,LOG_PART_CAP);
    if(system_len>LOG_PART_CAP)system_len=LOG_PART_CAP;
    vally_u32 used=system_len;
    static const char separator[]="\n--- PERF.LOG ---\n";
    for(vally_u32 i=0;i<sizeof(separator)-1&&used<sizeof(snapshot);++i)snapshot[used++]=(unsigned char)separator[i];
    vally_u32 perf_len=fs_read("","PERF.LOG",(char *)snapshot+used,sizeof(snapshot)-used);
    if(perf_len>sizeof(snapshot)-used)perf_len=sizeof(snapshot)-used;
    used+=perf_len;
    vally_u32 json_used=0;
    if(!append_text(json_body,&json_used,sizeof(json_body),"{\"message\":\"VallyOS automatic system logs\",\"branch\":\"codex/kernel-foundation\",\"content\":\"")||
       !append_base64(snapshot,used,&json_used)||
       !append_text(json_body,&json_used,sizeof(json_body),"\"}"))return 0;
    if(!build_path())return 0;
    vally_u32 address=0,length=0;
    if(!network_dns_resolve("api.github.com",&address))return 0;
    int result=tls_https_put_json(address,"api.github.com",log_path,github_token,json_body,json_used,
                                  response,sizeof(response)-1,&length);
    if(!result||length<12||response[0]!='H'||response[1]!='T'||response[2]!='T'||response[3]!='P')return 0;
    return response[9]=='2'&&response[10]=='0'&&(response[11]=='1'||response[11]=='0');
}
