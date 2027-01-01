#include "update_stage.h"
#include "update.h"
#include "update_key.h"
#include "update_boot.h"
#include "fs.h"
#include "memory.h"

static int load_state(vus_boot_state *s){
    if(efi_load_update_state(s,sizeof(*s))&&s->magic==VUS_STATE_MAGIC&&s->confirmed_slot<2&&
       s->candidate_slot<2&&s->trial<=2)return 1;
    s->magic=VUS_STATE_MAGIC;s->confirmed_version=s->candidate_version=0;
    s->confirmed_slot=s->candidate_slot=s->trial=s->installed=0;return 0;
}
int vus_key_available(void){return vally_update_public_key[0]==4;}
vally_u32 vus_minimum_version(void){
    vus_boot_state s;load_state(&s);
    return s.confirmed_version>VALLY_BUILD_VERSION?s.confirmed_version:VALLY_BUILD_VERSION;
}
vally_u32 vus_staged_version(void){
    vus_boot_state s;load_state(&s);
    return s.trial==1?s.candidate_version:0;
}
static vally_u32 le32(const vally_u8 *p){
    return (vally_u32)p[0]|((vally_u32)p[1]<<8)|((vally_u32)p[2]<<16)|((vally_u32)p[3]<<24);
}
/* Slot files are written image first and manifest last, after the old manifest was
   invalidated, so an interrupted write can never leave a valid-looking half update. */
int vus_install_package(const vally_u8 *manifest,const vally_u8 *signature,const void *image,vally_u32 size){
    if(!vus_key_available())return VUS_STAGE_NO_KEY;
    if(!fs_is_disk_backed())return VUS_STAGE_STORAGE;
    if(!manifest||!signature||!image||!size||size>32U*1024U*1024U||size>fs_max_file_size())return VUS_STAGE_FILES;
    vus_boot_state s;load_state(&s);
    vally_u32 minimum=s.confirmed_version>VALLY_BUILD_VERSION?s.confirmed_version:VALLY_BUILD_VERSION;
    if(!vus_verify(manifest,signature,vally_update_public_key,image,size,minimum)){
        return le32(manifest+4)<=minimum&&manifest[0]=='V'?VUS_STAGE_OLD:VUS_STAGE_INVALID;
    }
    vally_u32 version=le32(manifest+4);
    if(s.trial==1&&s.candidate_version==version)return VUS_STAGE_OK;      /* already staged */
    static const char *const files[2][3]={{"VUS0.EFI","VUS0.SIG","VUS0.VUS"},{"VUS1.EFI","VUS1.SIG","VUS1.VUS"}};
    if(!s.installed){s.confirmed_slot=0;if(s.confirmed_version<VALLY_BUILD_VERSION)s.confirmed_version=VALLY_BUILD_VERSION;}
    vally_u8 slot=s.installed?(vally_u8)(1-s.confirmed_slot):1;
    char invalid=0;
    if(fs_write("DOCUMENTS",files[slot][2],&invalid,1)!=1||
       fs_write("DOCUMENTS",files[slot][0],(const char *)image,size)!=size||
       fs_write("DOCUMENTS",files[slot][1],(const char *)signature,VUS_SIGNATURE_BYTES)!=VUS_SIGNATURE_BYTES||
       fs_write("DOCUMENTS",files[slot][2],(const char *)manifest,VUS_MANIFEST_BYTES)!=VUS_MANIFEST_BYTES)
        return VUS_STAGE_STORAGE;
    vki_state v={s.confirmed_version,s.candidate_version,s.confirmed_slot,s.candidate_slot,s.trial};
    s.trial=0;                                                   /* a new package replaces an older staged one */
    v.trial=0;
    if(!vki_stage(&v,version,slot))return VUS_STAGE_OLD;
    s.candidate_version=v.candidate_version;s.candidate_slot=v.candidate_slot;s.trial=v.trial;
    s.confirmed_version=v.confirmed_version;s.confirmed_slot=v.confirmed_slot;
    return efi_save_update_state(&s,sizeof(s))?VUS_STAGE_OK:VUS_STAGE_STORAGE;
}
int vus_stage_local(void){
    if(!vus_key_available())return VUS_STAGE_NO_KEY;
    if(!fs_is_disk_backed())return VUS_STAGE_STORAGE;
    vally_fs_entry entries[32];vally_u32 count=fs_list("DOCUMENTS",entries,32),size=0;
    for(vally_u32 i=0;i<count;++i){
        const char *a=entries[i].name,*b="UPDATE.EFI";
        while(*a&&*b&&*a==*b){++a;++b;}
        if(!*a&&!*b&&!entries[i].is_directory)size=entries[i].size;
    }
    if(!size||size>32U*1024U*1024U||size>fs_max_file_size())return VUS_STAGE_FILES;
    vally_u8 manifest[VUS_MANIFEST_BYTES],signature[VUS_SIGNATURE_BYTES];
    if(fs_read("DOCUMENTS","UPDATE.VUS",(char *)manifest,sizeof(manifest))!=sizeof(manifest)||
       fs_read("DOCUMENTS","UPDATE.SIG",(char *)signature,sizeof(signature))!=sizeof(signature))
        return VUS_STAGE_FILES;
    vally_u64 pages=((vally_u64)size+4095)/4096,addr=memory_alloc_pages(pages);
    if(!addr)return VUS_STAGE_MEMORY;
    int result=VUS_STAGE_FILES;
    if(fs_read("DOCUMENTS","UPDATE.EFI",(char *)addr,size)==size)
        result=vus_install_package(manifest,signature,(void *)addr,size);
    memory_free_pages(addr,pages);return result;
}
int vus_confirm_boot(void){
    int slot=vus_boot_slot();
    if(slot<0)return 0;
    vus_boot_state s;if(!load_state(&s))return 0;
    vki_state v={s.confirmed_version,s.candidate_version,s.confirmed_slot,s.candidate_slot,s.trial};
    if(!vki_confirm(&v,(vally_u8)slot))return 0;
    s.confirmed_version=v.confirmed_version;s.confirmed_slot=v.confirmed_slot;s.trial=v.trial;
    s.candidate_version=0;s.candidate_slot=s.confirmed_slot;s.installed=1;
    return efi_save_update_state(&s,sizeof(s));
}
