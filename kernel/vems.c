#include "vems.h"
vally_u32 vems_timer_rate(vally_u32 profile,vally_u64 idle_ms,int busy){
    if(profile==0)return 100;
    if(profile==1)return !busy&&idle_ms>=3000?20:50;
    if(profile==2)return !busy&&idle_ms>=1000?20:50;
    return 100;
}
