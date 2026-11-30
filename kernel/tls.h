#ifndef VALLY_TLS_H
#define VALLY_TLS_H
#include "boot_info.h"
int tls_https_get(vally_u32 address,const char *hostname,const char *path,
                  void *response,vally_u32 capacity,vally_u32 *length);
int tls_https_put_json(vally_u32 address,const char *hostname,const char *path,const char *token,
                       const void *body,vally_u32 body_length,void *response,
                       vally_u32 capacity,vally_u32 *length);
#endif
