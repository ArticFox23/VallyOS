#ifndef VALLY_WEB_WORKER_H
#define VALLY_WEB_WORKER_H
enum { WEB_JOB_NAVIGATE=1, WEB_JOB_BACK, WEB_JOB_FORWARD, WEB_JOB_RELOAD, WEB_JOB_LOGS,
       WEB_JOB_UPDATE_CHECK, WEB_JOB_UPDATE_DOWNLOAD };
int web_worker_start(int operation,const char *url);
void web_worker_step(void);
int web_worker_busy(void);
int web_worker_take_result(void);
int web_worker_succeeded(void);
void web_worker_cancel(void);
/* Called inside network polling loops. Returns nonzero when cancellation was requested. */
int web_worker_checkpoint(void);
int web_worker_owns_network(void);
#endif
