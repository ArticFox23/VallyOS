#include "password.h"
#include <bearssl.h>

static br_hmac_drbg_context random_state;
static int random_ready;
static void (*progress_callback)(vally_u32,vally_u32);
void password_set_progress(void (*callback)(vally_u32,vally_u32)){progress_callback=callback;}

void password_wipe(void *buffer,vally_u32 length){
    volatile vally_u8 *p=buffer;
    while(length--)*p++=0;
}

void password_seed(const void *seed,vally_u32 length){
    if(!seed||length<32)return;
    br_hmac_drbg_init(&random_state,&br_sha256_vtable,seed,length);
    random_ready=1;
}
int password_random_ready(void){return random_ready;}
int password_random_bytes(void *out,vally_u32 length){
    if(!random_ready||!out||!length)return 0;
    br_hmac_drbg_generate(&random_state,out,length);return 1;
}

static vally_u64 legacy_hash(const char *username,const char *password){
    vally_u64 h=14695981039346656037ULL;
    while(*username){h^=(vally_u8)*username++;h*=1099511628211ULL;}
    h^=255;h*=1099511628211ULL;
    while(*password){h^=(vally_u8)*password++;h*=1099511628211ULL;}
    return h;
}

/* PBKDF2-HMAC-SHA256, one 32-byte block (RFC 8018, section 5.2). */
static void derive(const char *password,const vally_u8 *salt,vally_u8 out[32]){
    br_hmac_key_context key;
    br_hmac_context ctx;
    vally_u8 u[32], index[4]={0,0,0,1};
    vally_u32 length=0;
    while(password[length])++length;
    br_hmac_key_init(&key,&br_sha256_vtable,password,length);
    br_hmac_init(&ctx,&key,0);
    br_hmac_update(&ctx,salt,VALLY_PASSWORD_SALT_SIZE);
    br_hmac_update(&ctx,index,sizeof(index));
    br_hmac_out(&ctx,u);
    for(vally_u32 j=0;j<32;++j)out[j]=u[j];
    for(vally_u32 i=1;i<VALLY_PASSWORD_ITERATIONS;++i){
        if(progress_callback&&(i&16383U)==0)progress_callback(i,VALLY_PASSWORD_ITERATIONS);
        br_hmac_init(&ctx,&key,0);
        br_hmac_update(&ctx,u,sizeof(u));
        br_hmac_out(&ctx,u);
        for(vally_u32 j=0;j<32;++j)out[j]^=u[j];
    }
    password_wipe(u,sizeof(u));
    password_wipe(&ctx,sizeof(ctx));
    password_wipe(&key,sizeof(key));
}
int password_derive_key(const char *password,const vally_u8 salt[VALLY_PASSWORD_SALT_SIZE],vally_u8 out[32]){
    if(!password||!salt||!out)return 0;
    derive(password,salt,out);return 1;
}

int password_set(vally_user_record *record,const char *password){
    if(!record||!password||!*password||!random_ready)return 0;
    br_hmac_drbg_generate(&random_state,record->salt,sizeof(record->salt));
    derive(password,record->salt,record->derived);
    record->magic=VALLY_USER_MAGIC;
    record->version=VALLY_USER_VERSION;
    record->password_hash=0;
    record->iterations=VALLY_PASSWORD_ITERATIONS;
    record->reserved=0;
    return 1;
}

int password_verify(const vally_user_record *record,const char *password){
    if(!record||!password||record->magic!=VALLY_USER_MAGIC)return 0;
    if(record->version==1)return legacy_hash(record->username,password)==record->password_hash;
    if(record->version!=VALLY_USER_VERSION||record->iterations!=VALLY_PASSWORD_ITERATIONS)return 0;
    vally_u8 derived[32],diff=0;
    derive(password,record->salt,derived);
    for(vally_u32 i=0;i<sizeof(derived);++i)diff|=derived[i]^record->derived[i];
    password_wipe(derived,sizeof(derived));
    return diff==0;
}
