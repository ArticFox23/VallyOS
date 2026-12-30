#ifndef VALLY_PASSWORD_H
#define VALLY_PASSWORD_H
#include "boot_info.h"
void password_set_progress(void (*callback)(vally_u32, vally_u32));
void password_seed(const void *seed, vally_u32 length);
int password_random_ready(void);
int password_random_bytes(void *out,vally_u32 length);
int password_derive_key(const char *password,const vally_u8 salt[VALLY_PASSWORD_SALT_SIZE],vally_u8 out[32]);
int password_set(vally_user_record *record,const char *password);
int password_verify(const vally_user_record *record,const char *password);
void password_wipe(void *buffer, vally_u32 length);
#endif
