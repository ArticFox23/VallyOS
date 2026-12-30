#ifndef VALLY_WEB_H
#define VALLY_WEB_H
#include "boot_info.h"
int web_navigate(const char *url);
int web_back(void);
int web_forward(void);
int web_reload(void);
void web_reset(void);
int web_is_iso_url(const char *url);
int web_download_iso(const char *url);
const char *web_current_url(void);
const char *web_page_text(void);
vally_u32 web_page_text_length(void);
const char *web_status(void);
vally_u32 web_link_count(void);
const char *web_link_url(vally_u32 index);
const char *web_link_at_offset(vally_u32 offset);
#endif
