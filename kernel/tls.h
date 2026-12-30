#ifndef VALLY_TLS_H
#define VALLY_TLS_H
#include "boot_info.h"
int tls_https_get(vally_u32 address,const char *hostname,const char *path,
                  void *response,vally_u32 capacity,vally_u32 *length);
#define TLS_STATUS_OK 0U
#define TLS_STATUS_TCP_CONNECT 1U
#define TLS_STATUS_RTC 2U
#define TLS_STATUS_HANDSHAKE 3U
#define TLS_STATUS_WRITE 4U
#define TLS_STATUS_CLOSED_EMPTY 5U
#define TLS_STATUS_READ 6U
#define TLS_STATUS_PARTIAL 7U
#define TLS_STATUS_TIMEOUT 8U
#define TLS_STATUS_CANCELLED 9U
vally_u32 tls_last_status(void);
int tls_last_ssl_error(void);
int tls_last_certificate_date_error(void);
int tls_https_put_json(vally_u32 address,const char *hostname,const char *path,const char *token,
                       const void *body,vally_u32 body_length,void *response,
                       vally_u32 capacity,vally_u32 *length);
#endif
