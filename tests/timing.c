// SPDX-License-Identifier: GPL-3.0-or-later
// Drive the real app and driver with virtual clocks. The worker is scheduled
// separately at its requested interval. A simulated pad samples at 125 Hz.
#define TIMING_SIM
#include "virtual_vita.h"
static u32 next_service, origin, previous_read;
static int started, reads, sent_at_start, sent_at_rest;
static int sceTouchPeek(int port,SceTouchData *t,int n){return 1;}
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    ++frame;
    assert(frame<4000);
    clock_us=us;
    const u32 period=interval_us(POLL_FAST+selected);
    const int hz=1000000u/period;
    if(active==RUNNING && (!started || (int32_t)(us-next_service)>=0)){
        service(clock_us);
        next_service=us+worker_delay(service_us,100u)+100u;
    }
    finish_stop();
    if(frame==3)join();
    if(frame==5)c->buttons=SCE_CTRL_CROSS;
    if(!started && pad.armed && frame>=12){
        assert(service_us==period);
        origin=us;
        started=1;
        sent_at_start=sent_count;
    }
    if(!started)return 1;
    u32 elapsed=us-origin;
    if(elapsed<3000000u){
        if(reads)assert(us-previous_read==period);
        previous_read=us;
        ++reads;
        c->timeStamp=1000000u+(elapsed<1000000u?elapsed:(elapsed/8000u)*8000u);
        // First second is a synthetic maximum-rate controller; next
        // second only changes on new 125 Hz timestamps, last is idle.
        if(elapsed<1000000u)c->lx=(reads&1)?0:255;
        else if(elapsed<2000000u)c->lx=(elapsed/8000u&1)?0:255;
        if(elapsed==1000000u){
            assert(sent_count-sent_at_start>=hz-1 && sent_count-sent_at_start<=hz+1);
            sent_at_start=sent_count;
        }
        if(elapsed==2000000u){
            assert(sent_count-sent_at_start>=124 && sent_count-sent_at_start<=126);
            sent_at_rest=sent_count;
        }
        us+=137u+(frame%13); // nonzero work paid out of the same slot
    }else{
        assert(reads==3*hz);
        c->buttons=SCE_CTRL_SELECT|SCE_CTRL_START;
        if(elapsed==3000000u){
            assert(sent_count-sent_at_rest>=17 && sent_count-sent_at_rest<=22);
            printf("OK virtual %d Hz: %d reads/3s, %d changed/s, %d reports/s at rest\n",
                   hz,reads,sent_at_rest-sent_at_start,sent_count-sent_at_rest);
        }
    }
    return 1;
}
int main(int argc,char **argv){
    assert(argc==2);
    selected=(unsigned)atoi(argv[1]);
    assert(selected<3);
    lookup=resolve_addr;bt_lock=enter_lock;bt_unlock=exit_lock;write_l2=fake_send;
    us=0xfff80000u;
    assert(!run_app());
    assert(started && exited==1 && opened==1 && armed==1 && cleanup==1);
    assert(is_neutral() && !unreported.rising && service_us==4000u);
}
