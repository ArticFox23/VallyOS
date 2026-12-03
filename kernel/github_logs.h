#ifndef VALLY_GITHUB_LOGS_H
#define VALLY_GITHUB_LOGS_H
int github_logs_set_token(const char *token);
int github_logs_set_repository(const char *repository);
int github_logs_set_branch(const char *branch);
int github_logs_has_token(void);
int github_logs_configured(void);
int github_logs_upload(void);
#endif
