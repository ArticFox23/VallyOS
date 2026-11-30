#ifndef VALLY_GITHUB_LOGS_H
#define VALLY_GITHUB_LOGS_H
int github_logs_set_token(const char *token);
int github_logs_configured(void);
int github_logs_upload(void);
#endif
