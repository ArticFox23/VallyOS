#include "update.h"
#include <bearssl.h>

static vally_u32 le32(const vally_u8 *p){
    return (vally_u32)p[0]|((vally_u32)p[1]<<8)|((vally_u32)p[2]<<16)|((vally_u32)p[3]<<24);
}
int vus_verify(const vally_u8 *m,const vally_u8 *sig,const vally_u8 *key,const void *image,
               vally_u32 length,vally_u32 minimum){
    if(!m||!sig||!key||(!image&&length)||!length||key[0]!=4||
       m[0]!='V'||m[1]!='U'||m[2]!='S'||m[3]!='1'||le32(m+4)<=minimum||le32(m+8)!=length)return 0;
    br_sha256_context ctx;vally_u8 hash[32],diff=0;
    br_sha256_init(&ctx);br_sha256_update(&ctx,image,length);br_sha256_out(&ctx,hash);
    for(unsigned i=0;i<32;++i)diff|=hash[i]^m[12+i];
    if(diff)return 0;
    br_sha256_init(&ctx);br_sha256_update(&ctx,m,VUS_MANIFEST_BYTES);br_sha256_out(&ctx,hash);
    br_ec_public_key pk={BR_EC_secp256r1,(unsigned char *)key,65};
    return br_ecdsa_i31_vrfy_raw(&br_ec_p256_m15,hash,sizeof(hash),&pk,sig,VUS_SIGNATURE_BYTES)!=0;
}
static int valid(const vki_state *s){
    return s&&s->confirmed_slot<2&&s->candidate_slot<2&&s->trial<=2;
}
int vki_stage(vki_state *s,vally_u32 version,vally_u8 slot){
    if(!valid(s)||s->trial||slot>1||slot==s->confirmed_slot||version<=s->confirmed_version)return 0;
    s->candidate_slot=slot;s->candidate_version=version;s->trial=1;return 1;
}
int vki_select(vki_state *s){
    if(!valid(s))return -1;
    if(s->trial==1){
        if(s->candidate_slot==s->confirmed_slot||s->candidate_version<=s->confirmed_version)return -1;
        s->trial=2;return s->candidate_slot;
    }
    if(s->trial==2){s->trial=0;s->candidate_version=0;s->candidate_slot=s->confirmed_slot;}
    return s->confirmed_slot;
}
int vki_confirm(vki_state *s,vally_u8 slot){
    if(!valid(s)||s->trial!=2||slot!=s->candidate_slot||slot==s->confirmed_slot||
       s->candidate_version<=s->confirmed_version)return 0;
    s->confirmed_slot=slot;s->confirmed_version=s->candidate_version;s->trial=0;return 1;
}
