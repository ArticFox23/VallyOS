#ifndef VALLY_VAULT_H
#define VALLY_VAULT_H
#include "boot_info.h"
enum { VAULT_OK=1,VAULT_INVALID=2,VAULT_EXISTS=3,VAULT_RANDOM=4,VAULT_IO=5 };
/* Creates a new file beside the source. Never removes or overwrites the source. */
int vault_transform(const char *directory,const char *name,const char *passphrase,int decrypt);
#endif
