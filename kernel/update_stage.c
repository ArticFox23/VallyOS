#include "update_stage.h"
#include "update.h"
#include "update_key.h"
#include "fs.h"
#include "memory.h"
/* Staging never changes the boot target. The boot manager must independently
   verify a candidate before selecting it. */
int vus_stage_local(void){
    if(vally_update_public_key[0]!=4)return VUS_STAGE_NO_KEY;
    if(!fs_is_disk_backed())return VUS_STAGE_STORAGE;
    vally_fs_entry entries[32];vally_u32 count=fs_list("DOCUMENTS",entries,32),size=0;
    for(vally_u32 i=0;i<count;++i){
        const char *a=entries[i].name,*b="UPDATE.EFI";
        while(*a&&*b&&*a==*b){++a;++b;}
        if(!*a&&!*b&&!entries[i].is_directory)size=entries[i].size;
    }
    if(!size||size>32U*1024U*1024U||size>fs_max_file_size())return VUS_STAGE_FILES;
    vally_u8 manifest[44],signature[64];
    if(fs_read("DOCUMENTS","UPDATE.VUS",(char *)manifest,sizeof(manifest))!=sizeof(manifest)||
       fs_read("DOCUMENTS","UPDATE.SIG",(char *)signature,sizeof(signature))!=sizeof(signature))
        return VUS_STAGE_FILES;
    vally_u64 pages=((vally_u64)size+4095)/4096,addr=memory_alloc_pages(pages);
    if(!addr)return VUS_STAGE_MEMORY;
    int result=VUS_STAGE_FILES;
    if(fs_read("DOCUMENTS","UPDATE.EFI",(char *)addr,size)==size){
        /* Until a protected boot-state store exists, the minimum is zero.
           This verifies authenticity, but does not enforce anti-rollback. */
        result=VUS_STAGE_INVALID;
        if(vus_verify(manifest,signature,vally_update_public_key,(void *)addr,size,0)){
            char invalid=0;result=VUS_STAGE_STORAGE;
            if(fs_write("DOCUMENTS","STAGE.VUS",&invalid,1)==1&&
               fs_write("DOCUMENTS","CANDIDATE.EFI",(char *)addr,size)==size&&
               fs_write("DOCUMENTS","CANDIDATE.SIG",(char *)signature,sizeof(signature))==sizeof(signature)&&
               fs_write("DOCUMENTS","STAGE.VUS",(char *)manifest,sizeof(manifest))==sizeof(manifest))
                result=VUS_STAGE_OK;
        }
    }
    memory_free_pages(addr,pages);return result;
}
