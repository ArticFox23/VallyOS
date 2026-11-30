#ifndef VALLY_TLS_H
#define VALLY_TLS_H
#include "boot_info.h"
int tls_https_get(vally_u32 address,const char *hostname,const char *path,
                  void *response,vally_u32 capacity,vally_u32 *length);
#endif
