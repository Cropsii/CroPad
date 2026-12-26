#define APP_SIM
#define main run_app
#include "../src/app.c"
#undef main
static int valid=1,idle=1;
int cro141Call(int op,u32 b,u32 a){
    switch(op){
    case ABI:return valid?DRIVER_ABI:0;
    case OPEN:opened++;return 0;
    case ARM:armed++;return 0;
    case END:ended++;return 0;
    case IDLE:return idle;
    case POLL:
        if(frame==358){assert(b&64);assert(poll_rate(b)==POLL_FAST);return POLL_BUSY;}
        if(frame==359){assert(b&64);detected++;}
        if(frame==360)assert(!(b&64));
        if(frame>=340&&frame<=350){assert((b&0xf0fffu)==(8u<<16)&&a==CENTER);neutral_count++;}
        return LINK|CONTROL|INTERRUPT|((opened==armed)?LIVE:0);
    default:return 0;
    }
}
int main(void){
    UI ui={0}; StartupLog log={0}; bool bound=false;
    valid=0;
    assert(driver_ready(&log,&ui,&bound)==-120&&!bound&&!opened&&!ended);
    valid=1;idle=0;
    assert(driver_ready(&log,&ui,&bound)==-117&&!bound&&!opened&&!ended);
    idle=1;
    puts("OK incompatible and busy resident drivers never opened or stopped");
    assert(!run_app());
    assert(off==1&&on==1&&neutral_count==11&&detected==1);
    assert(opened==2&&ended==2&&armed==2&&cleanup==1&&exited==1);
    puts("OK live app: confirm, screen off/wake, menu neutral, remap, disconnect, reconnect, exit");
}
