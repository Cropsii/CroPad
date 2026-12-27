// SPDX-License-Identifier: GPL-3.0-or-later
// Drive the live app and driver together with Windows opening a saved DS4
// connection before, during, and after the Vita's own request.
#define TIMING_SIM
#define DS_SIM
#include "virtual_vita.h"

enum { WINDOWS_FIRST, BUSY_BOTH, CROSSED, LATE_OPEN, RECONNECT, SEARCH, REFUSED, ROUTE_LOST };
static int scenario,requests[3],started_exit,failed_at;
static u32 sent_at[3];
static bool first_report;
static int observe(void *dst,int cid,const char *fmt,const void *bytes,int n){
    const u8 *b=bytes;
    if(cid==1 && n==8 && b[0]==2){
        int i=b[4]==17 ? 1 : 2;
        assert(linked && b[4]==(i==1 ? 17 : 19) && !pad.armed && !scanning);
        assert(i!=2 || (state(&pad)&CONTROL));
        assert(requests[i]<4);
        if(requests[i]){
            const u32 delays[]={750000u,2000000u,4000000u};
            assert(us-sent_at[i]>=delays[requests[i]-1]);
        }
        sent_at[i]=us;
        ++requests[i];
    }
    if(cid==0x45 && !first_report){
        assert(pad.armed && linked && n==11 && b[6]==8 && !b[7]);
        first_report=true;
    }
    return fake_send(dst,cid,fmt,bytes,n);
}
static int sceTouchPeek(int port,SceTouchData *t,int n){return 1;}

static void answer(int i){
    Channel *ch=&pad.ch[i];
    u8 id=ch->requested;
    assert(id && !first_report);
    u8 result=scenario==REFUSED ? 2 : 4;
    if(scenario==BUSY_BOTH && requests[i]==4){
        inbound(1,(u8[]){3,id,8,0,0x43+i,0,0x78+i,0,0,0,0,0},12);
        inbound(1,(u8[]){4,18,4,0,0x78+i,0,0,0},8);
        inbound(1,(u8[]){5,ch->id,6,0,0x78+i,0,0,0,0,0},10);
        return;
    }
    u8 reply[]={3,id,8,0,0,0,0x78+i,0,result,0,0,0};
    if(scenario==CROSSED && i==2){
        // Incoming interrupt channel beats the response to our request.
        open_channel(i);
        assert(!claim(&pad,1,reply,sizeof reply));
        return;
    }
    inbound(1,reply,sizeof reply);
    if(scenario==CROSSED && requests[i]==4){
        // The last refusal and Windows' own request arrive in one worker tick.
        open_channel(i);
        assert(!ch->refused);
    }
}

static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    ++frame;assert(frame<6000);
    clock_us=us;
    c->timeStamp=us;
    if(active==RUNNING)service(clock_us);
    finish_stop();
    assert(valid_pc(mock_pc) && mock_pc.profile==1);
    if(frame==1)return 1;
    if(opened==2 && !started_exit){
        if(scenario==ROUTE_LOST)available=1;
        assert(scenario>=RECONNECT && dial_calls==1);
        assert(disconnect_calls==(scenario==RECONNECT));
        if(scenario==SEARCH){assert(scanning && !dial.once);started_exit=frame;}
        else if(!linked){
            assert(!scanning && dial.once);
            // The async disconnect event may arrive in the new window.
            if(scenario==RECONNECT){
                next_ev=(SceBtEvent){6,123,0x45};
                service(clock_us);
                assert(dial.once && dial.phase==D_START);
            }
            join();
        }
    }
    if(scenario==WINDOWS_FIRST){
        if(frame==10){
            next_ev=(SceBtEvent){5,123,0x45};
            service(clock_us);
        }
        if(frame==150)open_channel(1);
        if(frame==210)open_channel(2);
        assert(!requests[1] && !requests[2] && !dial_calls);
    }
    if(echo.target && !linked && !echo.confirmed){
        u8 reply[12];memcpy(reply,echo.request,12);reply[0]=9;
        inbound(1,reply,12);
        service(clock_us);
        assert(linked && dial_status()==D_HOST);
    }
    if(!started_exit && opened==1){
        if(pad.ch[1].requested)answer(1);
        if(pad.ch[2].requested)answer(2);
        if(dial_status()==D_RETRY){
            assert(!first_report && !disconnect_calls);
            if(scenario==LATE_OPEN && us-sent_at[1]>=300000u){
                open_channel(1);open_channel(2);
                c->buttons=SCE_CTRL_CROSS;
            }
        }
        if(dial.phase==D_FAILED){
            assert(scenario>=RECONNECT && !first_report && !disconnect_calls);
            assert(requests[1]==(scenario==REFUSED ? 1 : 4));
            if(!failed_at)failed_at=frame;
            if(frame==failed_at+40){
                if(scenario==ROUTE_LOST)available=0; // route gone just before X
                c->buttons=scenario==SEARCH ? SCE_CTRL_SQUARE : SCE_CTRL_CROSS;
            }
        }
    }
    if(pad.armed && !started_exit){
        assert(first_report && !scanning && !dial.once);
        if(scenario==BUSY_BOTH)assert(requests[1]==4 && requests[2]==4 && channel_retries==6);
        if(scenario==CROSSED)assert(requests[1]==4 && requests[2]==1 && channel_retries==3);
        if(scenario==LATE_OPEN)assert(requests[1]==1 && !requests[2] && !channel_retries);
        started_exit=frame;
    }
    if(started_exit)c->buttons=SCE_CTRL_SELECT|SCE_CTRL_START;
    return 1;
}

int main(int argc,char **argv){
    assert(argc==2);scenario=atoi(argv[1]);
    assert(scenario>=WINDOWS_FIRST && scenario<=ROUTE_LOST);
    lookup=resolve_addr;bt_lock=enter_lock;bt_unlock=exit_lock;write_l2=observe;
    mock_pc=(PC){123,0x45,1};
    page_result=(int)0x802f020a; // Windows already shows the Vita connected
    us=UINT32_MAX-2100000u;
    assert(!run_app());
    assert(exited==1 && cleanup==1 && started_exit && !active && !other_lookups);
    assert(opened==(scenario>=RECONNECT ? 2 : 1) && ended==opened);
    assert(first_report==(scenario!=SEARCH));
    assert(disconnect_calls==(scenario==RECONNECT ? 2 : scenario==SEARCH ? 0 : 1));
    assert(same_pc(mock_pc,(PC){123,0x45,1}));
    const char *names[]={"PC opens both channels before Vita", "independent channel retries across wrap",
        "incoming channel supersedes busy reply", "late PC cancels backoff without leaking X",
        "X reconnects only the saved PC",
        "new search keeps base link", "permanent refusal skips automatic retries",
        "stale route cannot disconnect a device"};
    printf("OK DS4 reconnect: %s\n",names[scenario]);
}
