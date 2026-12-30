#include <assert.h>
#include <string.h>
#include <bearssl.h>
#include "../kernel/password.h"
#include "../kernel/vault.h"
#include "../kernel/update.h"
#include "../kernel/fs.h"
#include "../kernel/vems.h"

static char names[4][24]={{"NOTE.TXT"}};
static char files[4][4096]={{"private text"}};
static unsigned sizes[4]={12},used=1;
vally_u32 fs_list(const char *dir,vally_fs_entry *out,vally_u32 cap){
    (void)dir;unsigned n=used<cap?used:cap;
    for(unsigned i=0;i<n;++i){memset(&out[i],0,sizeof(out[i]));strcpy(out[i].name,names[i]);out[i].size=sizes[i];}
    return n;
}
vally_u32 fs_read(const char *dir,const char *name,char *out,vally_u32 cap){
    (void)dir;
    for(unsigned i=0;i<used;++i){
        if(!strcmp(name,names[i])){
            unsigned n=sizes[i]<cap?sizes[i]:cap;memcpy(out,files[i],n);return n;
        }
    }
    return 0;
}
vally_u32 fs_write(const char *dir,const char *name,const char *data,vally_u32 size){
    (void)dir;if(used>=4||size>4096||strlen(name)>=24)return 0;
    strcpy(names[used],name);memcpy(files[used],data,size);sizes[used++]=size;return size;
}
int main(void){
    unsigned char seed[32]={1};
    assert(vault_transform("","NOTE.TXT","a long passphrase",0)==VAULT_RANDOM);
    password_seed(seed,sizeof(seed));
    assert(vault_transform("","NOTE.TXT","a long passphrase",0)==VAULT_OK);
    assert(!strcmp(names[1],"NOTE.TXT.VLT")&&memcmp(files[1]+36,"private text",12));
    assert(vault_transform("","NOTE.TXT","a long passphrase",0)==VAULT_EXISTS);
    assert(vault_transform("","NOTE.TXT.VLT","wrong passphrase",1)==VAULT_EXISTS);
    strcpy(names[0],"OTHER.TXT");
    assert(vault_transform("","NOTE.TXT.VLT","wrong passphrase",1)==VAULT_INVALID);
    files[1][36]^=1;
    assert(vault_transform("","NOTE.TXT.VLT","a long passphrase",1)==VAULT_INVALID);
    files[1][36]^=1;
    assert(vault_transform("","NOTE.TXT.VLT","a long passphrase",1)==VAULT_OK);
    assert(!memcmp(files[2],"private text",12));

    unsigned char scalar[32]={0},pub[65],hash[32],sig[64],manifest[44]={ 'V','U','S','1',2,0,0,0,3,0,0,0 };
    scalar[31]=1;br_ec_private_key sk={BR_EC_secp256r1,scalar,sizeof(scalar)};
    br_ec_public_key pk;assert(br_ec_compute_pub(&br_ec_p256_m15,&pk,pub,&sk)==65);
    br_sha256_context sha;br_sha256_init(&sha);br_sha256_update(&sha,"abc",3);br_sha256_out(&sha,manifest+12);
    br_sha256_init(&sha);br_sha256_update(&sha,manifest,sizeof(manifest));br_sha256_out(&sha,hash);
    assert(br_ecdsa_i31_sign_raw(&br_ec_p256_m15,&br_sha256_vtable,hash,&sk,sig)==64);
    assert(vus_verify(manifest,sig,pub,"abc",3,1));
    assert(!vus_verify(manifest,sig,pub,"abc",3,2));
    assert(!vus_verify(manifest,sig,pub,"abd",3,1));
    sig[0]^=1;assert(!vus_verify(manifest,sig,pub,"abc",3,1));
    vki_state state={1,0,0,0,0};
    assert(vki_stage(&state,2,1)&&vki_select(&state)==1&&state.trial==2);
    assert(vki_select(&state)==0&&state.trial==0);
    assert(vki_stage(&state,2,1)&&vki_select(&state)==1&&vki_confirm(&state,1));
    assert(vki_select(&state)==1&&state.confirmed_version==2);
    assert(vems_timer_rate(0,10000,0)==100);
    assert(vems_timer_rate(1,2999,0)==50&&vems_timer_rate(1,3000,0)==20);
    assert(vems_timer_rate(2,1000,1)==50&&vems_timer_rate(2,1000,0)==20);
    return 0;
}
