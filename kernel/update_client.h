#ifndef VALLY_UPDATE_CLIENT_H
#define VALLY_UPDATE_CLIENT_H
#include "boot_info.h"
enum { UPDATE_IDLE=0, UPDATE_CHECKING, UPDATE_UP_TO_DATE, UPDATE_AVAILABLE, UPDATE_DOWNLOADING,
       UPDATE_READY_RESTART, UPDATE_ERROR };
void update_client_reset(void);                      /* call when the Updates page opens */
void update_client_select_channel(vally_u32 channel); /* 0 stable, 1 beta, 2 insider */
void update_client_begin_check(void);              /* UI thread: shows "checking" at once */
void update_client_begin_download(void);
int update_client_check(void);                       /* blocking; run from the network worker */
int update_client_download(void);                    /* blocking; run from the network worker */
vally_u32 update_client_state(void);
vally_u32 update_client_remote_version(void);
vally_u32 update_client_remote_size(void);
vally_u32 update_client_local_version(void);
const char *update_client_message(void);
#endif
