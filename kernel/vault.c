#include "vault.h"
#include "password.h"
#include "fs.h"
#include <bearssl.h>

/* VLT1 | salt[16] | nonce[12] | length LE32 | ciphertext | GCM tag[16]. */
#define CAP 4096U
#define HEADER 36U
#define TAG 16U
static vally_u8 buffer[CAP];
static int equal(const char *a,const char *b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
static vally_u32 length(const char *s){vally_u32 n=0;while(s[n])++n;return n;}
static void put32(vally_u8 *p,vally_u32 v){for(unsigned i=0;i<4;++i)p[i]=(vally_u8)(v>>(8*i));}
static vally_u32 get32(const vally_u8 *p){return (vally_u32)p[0]|((vally_u32)p[1]<<8)|((vally_u32)p[2]<<16)|((vally_u32)p[3]<<24);}
static void gcm(br_gcm_context *g,br_aes_ct_ctr_keys *aes,const vally_u8 *key,const vally_u8 *header){
    br_aes_ct_ctr_init(aes,key,32);
    br_gcm_init(g,&aes->vtable,br_ghash_ctmul);
    br_gcm_reset(g,header+20,12);
    br_gcm_aad_inject(g,header,HEADER);br_gcm_flip(g);
}
int vault_transform(const char *dir,const char *name,const char *pass,int decrypt){
    char dest[VALLY_FS_NAME_CAPACITY];vally_u32 n=0,size=0;int result=VAULT_INVALID;
    vally_fs_entry entries[32];
    if(!dir||!name||!pass||length(pass)<12)return VAULT_INVALID;
    n=length(name);if(!n||n>=sizeof(dest))return VAULT_INVALID;
    for(unsigned i=0;i<n;++i)dest[i]=name[i];
    if(decrypt){
        if(n<=4||!equal(name+n-4,".VLT"))return VAULT_INVALID;
        dest[n-4]=0;
    }else{
        if(n+4>=sizeof(dest))return VAULT_INVALID;
        dest[n++]='.';dest[n++]='V';dest[n++]='L';dest[n++]='T';dest[n]=0;
    }
    vally_u32 count=fs_list(dir,entries,32);int found=0;
    for(unsigned i=0;i<count;++i){
        if(equal(entries[i].name,dest))return VAULT_EXISTS;
        if(equal(entries[i].name,name)&&!entries[i].is_directory){size=entries[i].size;found=1;}
    }
    if(!found||size>CAP||(!decrypt&&size>CAP-HEADER-TAG)||(decrypt&&size<HEADER+TAG))return VAULT_INVALID;
    vally_u8 key[32];br_gcm_context ctx;br_aes_ct_ctr_keys aes;
    if(decrypt){
        if(fs_read(dir,name,(char *)buffer,size)!=size)goto done;
        if(buffer[0]!='V'||buffer[1]!='L'||buffer[2]!='T'||buffer[3]!='1'||get32(buffer+32)!=size-HEADER-TAG)goto done;
        if(!password_derive_key(pass,buffer+4,key))goto done;
        gcm(&ctx,&aes,key,buffer);
        br_gcm_run(&ctx,0,buffer+HEADER,size-HEADER-TAG);
        if(!br_gcm_check_tag(&ctx,buffer+size-TAG))goto done;
        size-=HEADER+TAG;
        result=fs_write(dir,dest,(const char *)(buffer+HEADER),size)==size?VAULT_OK:VAULT_IO;
    }else{
        buffer[0]='V';buffer[1]='L';buffer[2]='T';buffer[3]='1';
        if(!password_random_bytes(buffer+4,28)){result=VAULT_RANDOM;goto done;}
        put32(buffer+32,size);
        if(fs_read(dir,name,(char *)(buffer+HEADER),size)!=size||!password_derive_key(pass,buffer+4,key))goto done;
        gcm(&ctx,&aes,key,buffer);
        br_gcm_run(&ctx,1,buffer+HEADER,size);
        br_gcm_get_tag(&ctx,buffer+HEADER+size);
        size+=HEADER+TAG;
        result=fs_write(dir,dest,(const char *)buffer,size)==size?VAULT_OK:VAULT_IO;
    }
done:
    password_wipe(key,sizeof(key));password_wipe(&ctx,sizeof(ctx));
    password_wipe(&aes,sizeof(aes));password_wipe(buffer,sizeof(buffer));
    return result;
}
