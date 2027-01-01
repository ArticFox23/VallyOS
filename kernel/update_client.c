#include "update_client.h"
#include "update.h"
#include "update_stage.h"
#include "update_boot.h"
#include "web.h"
#include "memory.h"

#define UPDATE_IMAGE_CAP (8U*1024U*1024U)
#define UPDATE_HEADER_ALLOWANCE 65536U

static vally_u32 state_value,remote_version,remote_size,channel_index;
static char message[96];

static void set_message(const char *text){
    vally_u32 i=0;while(text[i]&&i+1<sizeof(message)){message[i]=text[i];++i;}message[i]=0;
}
static vally_u32 le32(const vally_u8 *p){
    return (vally_u32)p[0]|((vally_u32)p[1]<<8)|((vally_u32)p[2]<<16)|((vally_u32)p[3]<<24);
}
static const char *base_url(void){
    static const char *const urls[3]={
        "https://github.com/ArticFox23/VallyOS/releases/download/update-stable/",
        "https://github.com/ArticFox23/VallyOS/releases/download/update-beta/",
        "https://github.com/ArticFox23/VallyOS/releases/download/update-insider/"};
    return urls[channel_index<3?channel_index:0];
}
static int make_url(char *out,vally_u32 cap,const char *file){
    vally_u32 n=0;const char *b=base_url();
    while(*b&&n+1<cap)out[n++]=*b++;
    while(*file&&n+1<cap)out[n++]=*file++;
    out[n]=0;return !*file;
}
vally_u32 update_client_state(void){return state_value;}
vally_u32 update_client_remote_version(void){return remote_version;}
vally_u32 update_client_remote_size(void){return remote_size;}
vally_u32 update_client_local_version(void){return vus_minimum_version();}
const char *update_client_message(void){return message;}

void update_client_select_channel(vally_u32 channel){
    channel_index=channel<3?channel:0;remote_version=remote_size=0;
    if(state_value!=UPDATE_CHECKING&&state_value!=UPDATE_DOWNLOADING)update_client_reset();
}
void update_client_reset(void){
    remote_version=remote_size=0;
    vally_u32 staged=vus_staged_version();
    if(staged){state_value=UPDATE_READY_RESTART;remote_version=staged;set_message("UPDATE DOWNLOADED - RESTART TO INSTALL");}
    else if(!vus_key_available()){state_value=UPDATE_ERROR;set_message("THIS BUILD HAS NO UPDATE SIGNING KEY");}
    else{state_value=UPDATE_IDLE;set_message("");}
}
static unsigned char *allocate(vally_u64 *pages,vally_u32 capacity){
    *pages=((vally_u64)capacity+UPDATE_HEADER_ALLOWANCE+4095)/4096;
    return (unsigned char *)memory_alloc_pages(*pages);
}
void update_client_begin_check(void){state_value=UPDATE_CHECKING;set_message("CHECKING FOR UPDATES");}
void update_client_begin_download(void){state_value=UPDATE_DOWNLOADING;set_message("DOWNLOADING UPDATE");}
int update_client_check(void){
    if(!vus_key_available()){state_value=UPDATE_ERROR;set_message("THIS BUILD HAS NO UPDATE SIGNING KEY");return 0;}
    state_value=UPDATE_CHECKING;set_message("CHECKING FOR UPDATES");
    char url[256];if(!make_url(url,sizeof(url),"UPDATE.VUS")){state_value=UPDATE_ERROR;return 0;}
    vally_u64 pages;unsigned char *buffer=allocate(&pages,4096);
    if(!buffer){state_value=UPDATE_ERROR;set_message("NOT ENOUGH MEMORY");return 0;}
    vally_u32 size=0;int ok=web_fetch_binary(url,buffer,4096,&size);
    if(!ok){state_value=UPDATE_ERROR;set_message(web_status());}
    else if(size!=VUS_MANIFEST_BYTES||buffer[0]!='V'||buffer[1]!='U'||buffer[2]!='S'||buffer[3]!='1'){
        ok=0;state_value=UPDATE_ERROR;set_message("UPDATE INFORMATION IS NOT VALID");
    }else{
        remote_version=le32(buffer+4);remote_size=le32(buffer+8);
        vally_u32 current=vus_minimum_version(),staged=vus_staged_version();
        if(staged&&staged==remote_version){state_value=UPDATE_READY_RESTART;set_message("UPDATE DOWNLOADED - RESTART TO INSTALL");}
        else if(remote_version>current){state_value=UPDATE_AVAILABLE;set_message("A NEW UPDATE IS AVAILABLE");}
        else{state_value=UPDATE_UP_TO_DATE;set_message("VALLYOS IS UP TO DATE");}
    }
    memory_free_pages((vally_u64)buffer,pages);return ok;
}
int update_client_download(void){
    state_value=UPDATE_DOWNLOADING;
    vally_u64 pages;unsigned char *image=allocate(&pages,UPDATE_IMAGE_CAP);
    if(!image){state_value=UPDATE_ERROR;set_message("NOT ENOUGH MEMORY");return 0;}
    vally_u8 manifest[VUS_MANIFEST_BYTES],signature[VUS_SIGNATURE_BYTES];
    char url[256];vally_u32 size=0;int ok=0;
    set_message("DOWNLOADING UPDATE INFORMATION");
    if(make_url(url,sizeof(url),"UPDATE.VUS")&&web_fetch_binary(url,image,4096,&size)&&size==VUS_MANIFEST_BYTES){
        for(vally_u32 i=0;i<VUS_MANIFEST_BYTES;++i)manifest[i]=image[i];
        set_message("DOWNLOADING SIGNATURE");
        if(make_url(url,sizeof(url),"UPDATE.SIG")&&web_fetch_binary(url,image,4096,&size)&&size==VUS_SIGNATURE_BYTES){
            for(vally_u32 i=0;i<VUS_SIGNATURE_BYTES;++i)signature[i]=image[i];
            set_message("DOWNLOADING UPDATE FILE");
            if(make_url(url,sizeof(url),"UPDATE.EFI")&&web_fetch_binary(url,image,UPDATE_IMAGE_CAP,&size))ok=1;
        }
    }
    if(!ok){state_value=UPDATE_ERROR;set_message(web_status());}
    else{
        set_message("VERIFYING SIGNATURE AND SAVING");
        int result=vus_install_package(manifest,signature,image,size);
        if(result==VUS_STAGE_OK){
            remote_version=le32(manifest+4);state_value=UPDATE_READY_RESTART;
            set_message("UPDATE DOWNLOADED - RESTART TO INSTALL");
        }else{
            ok=0;state_value=UPDATE_ERROR;
            set_message(result==VUS_STAGE_INVALID?"UPDATE REJECTED: SIGNATURE OR FILE DOES NOT MATCH":
                        result==VUS_STAGE_OLD?"UPDATE IS NOT NEWER THAN THIS SYSTEM":
                        result==VUS_STAGE_NO_KEY?"THIS BUILD HAS NO UPDATE SIGNING KEY":
                        result==VUS_STAGE_MEMORY?"NOT ENOUGH MEMORY":
                        result==VUS_STAGE_FILES?"UPDATE FILE IS TOO LARGE":"COULD NOT SAVE UPDATE TO DISK");
        }
    }
    memory_free_pages((vally_u64)image,pages);return ok;
}
