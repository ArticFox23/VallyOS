#include "web_worker.h"
#include "web.h"
#include "interrupts.h"
#include "github_logs.h"
#include "update_client.h"

/* A cooperative kernel worker. It shares the kernel address space and owns
   the network while a request is active. No network operation runs on a
   second CPU. Switching occurs only at explicit polling checkpoints. */
extern void web_context_switch(void **previous,void *next);
static __attribute__((aligned(16))) unsigned char worker_stack[131072];
static void *ui_sp,*worker_sp;
static int initialized,busy,running,cancelled,result_ready,operation,success;
static char target[256];
static vally_u64 last_yield;
static void yield_worker(void){
    running=0;
    web_context_switch(&worker_sp,ui_sp);
    running=1;
}
static void worker_main(void){
    for(;;){
        if(operation==WEB_JOB_NAVIGATE&&web_is_iso_url(target))success=web_download_iso(target);
        else if(operation==WEB_JOB_NAVIGATE)success=web_navigate(target);
        else if(operation==WEB_JOB_BACK)success=web_back();
        else if(operation==WEB_JOB_FORWARD)success=web_forward();
        else if(operation==WEB_JOB_RELOAD)success=web_reload();
        else if(operation==WEB_JOB_LOGS)success=github_logs_upload();
        else if(operation==WEB_JOB_UPDATE_CHECK)success=update_client_check();
        else if(operation==WEB_JOB_UPDATE_DOWNLOAD)success=update_client_download();
        busy=0;result_ready=operation;
        yield_worker();
    }
}
int web_worker_start(int op,const char *url){
    if(busy||op<WEB_JOB_NAVIGATE||op>WEB_JOB_UPDATE_DOWNLOAD)return 0;
    if(op==WEB_JOB_NAVIGATE&&(!url||!url[0]))return 0;
    if(op==WEB_JOB_UPDATE_CHECK)update_client_begin_check();
    if(op==WEB_JOB_UPDATE_DOWNLOAD)update_client_begin_download();
    unsigned n=0;if(url)while(url[n]&&n+1<sizeof(target)){target[n]=url[n];++n;}
    if(url&&url[n])return 0;
    target[n]=0;
    if(!initialized){
        for(unsigned i=0;i<sizeof(worker_stack);++i)worker_stack[i]=0;
        /* Eight saved GPRs, ten XMM registers, and a return address.
           Reserve the Windows x64 shadow space for the entry function. */
        unsigned char *ret=worker_stack+sizeof(worker_stack)-48;
        *(void **)ret=(void *)worker_main;
        worker_sp=ret-224;initialized=1;
    }
    operation=op;cancelled=0;result_ready=0;busy=1;return 1;
}
void web_worker_step(void){
    if(!busy||running)return;
    running=1;last_yield=timer_milliseconds();
    web_context_switch(&ui_sp,worker_sp);
    running=0;
}
int web_worker_busy(void){return busy;}
int web_worker_owns_network(void){return running;}
int web_worker_take_result(void){int ready=result_ready;result_ready=0;return ready;}
int web_worker_succeeded(void){return success;}
void web_worker_cancel(void){if(busy)cancelled=1;}
int web_worker_checkpoint(void){
    if(!running)return 0;
    if(cancelled)return 1;
    if(timer_milliseconds()-last_yield>=10)yield_worker();
    return cancelled;
}
