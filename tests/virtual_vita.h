// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise both sides of the actual CroPad ABI together. Fake just the Vita
// APIs, controller samples, remote traffic, time and kernel scheduling.
#define APP_SIM 1
#define ROAM_SIM 1
#define HOST_TEST 1
#define main run_app
#include "../src/app.c"
#undef main
#include "../src/driver.c"
static int remote,other,sent_count,other_lookups,fail_report;
static Packet last_report;
#ifdef DS_SIM
static u8 ds_wire[DS4_MAX_PACKET],feature[DS4_MAX_PACKET];
static int ds_len,feat_len;
#endif
static u32 old_epoch;
static void *resolve_addr(void *ignored, int kind, u32 a,u32 b){
    assert(kind==1);
    if(a==987){++other_lookups;return &other;}
    return available&&a==123&&b==0x45?&address:NULL;
}
static int enter_lock(void){assert(!bt_locked);bt_locked=1;return 0;}
static void exit_lock(void){bt_locked=0;}
static int fake_send(void *dst,int cid,const char *fmt,const void *bytes,int n){
    assert(dst==&address&&!strcmp(fmt,"#"));
#ifdef DS_SIM
    if(cid==0x44){
        assert(n>0&&n<=DS4_MAX_PACKET);
        memcpy(feature,bytes,n);feat_len=n;
    }
    if(cid==0x45){
        assert(n==11||n==79);
        memcpy(ds_wire,bytes,n);ds_len=n;sent_count++;
    }
#else
    if(cid==0x45){
        assert(n==9);
        if(fail_report)return -1012;
        memcpy(last_report.v,bytes,9);sent_count++;
    }
#endif
    return 0;
}
static int is_neutral(void){return !memcmp(last_report.v,neutral().v,9);}
static int handle=0x42;
static void inbound(u16 cid,const u8 *cmd,int size){
    u8 p[64]={handle,0x20,size+4,0,size,0,cid,0};
    memcpy(p+8,cmd,size);
    assert(!rx(&remote,p,size+8));
}
static void open_channel(int i){
    inbound(1,(u8[]){2,10,4,0,i==1?17:19,0,0x43+i,0},8);
    inbound(1,(u8[]){4,18,4,0,0x78+i,0,0,0},8);
    inbound(1,(u8[]){5,pad.ch[i].id,6,0,0x78+i,0,0,0,0,0},10);
}
static void close_channel(int i){
    inbound(1,(u8[]){6,41,4,0,0x78+i,0,0x43+i,0},8);
}
static void join(void){
    // Windows with a cached SDP profile can start directly with HID channels.
    next_ev=(SceBtEvent){5,123,0x45};
    open_channel(1);open_channel(2);
    service(clock_us);
    assert(echo.target&&!linked&&!echo.confirmed);
    for(int i=0;i<2;i++){
        inbound(1,(u8[]){9,echo.request[1],0,0},4);
        service(clock_us);
    }
    assert(linked&&(route&EMPTY_OK)&&!pad.armed&&!pending);
}
static void finish_stop(void){
    if(active==STOPPING || active==STOPPING_PC || active==STOPPING_RECONNECT){
        if(!deferred.id)tick(clock_us,1);
        scanning=0;clear_previous();
        deferred=(SceBtEvent){0};forget();active=STOPPED;
    }
}
static int mock_bt_config,mock_idle_timeout,mock_scan_error,mock_poll_error,mock_open_error,mock_busy;
int cro141Call(int op,u32 b,u32 a){
    clock_us=us;
    if(op==OPEN && mock_open_error)return mock_open_error;
    if(op==POLL && mock_poll_error)return mock_poll_error;
    if(op==IDLE && mock_busy)return 0;
    if(op==IDLE && mock_idle_timeout && active==STOPPING)return 0;
    if(op==IDLE)finish_stop();
    int r=dispatch(op,b,a);
    if(op==OPEN){assert(!r);++opened;}
    if(op==INIT_RUN){
        assert(!r&&init_request==(int)b);
        if(b==BT_EVENTS_ONLY)begin_window(clock_us);
        if(b==BT_SCAN)scanning=!dial.once;
        if(b==BT_COMMIT){if(dial.once)previous.since=clock_us;scan_start=heartbeat=clock_us;active=RUNNING;}
        init_request=0; ++next_stage;init_result=0;
        if(b==BT_SCAN && mock_scan_error){
            init_result=session_error=mock_scan_error;
            active=STOPPING;
        }
        if(b==BT_CONFIG && mock_bt_config){
            init_detail=mock_bt_config==-102 ? 0 : (u32)mock_bt_config;
            init_result=session_error=mock_bt_config;
            active=STOPPING;
        }
    }
    if(op==ARM){assert(!r);++armed;}
    if(op==END)ended++;
    return r;
}
