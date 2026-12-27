// SPDX-License-Identifier: GPL-3.0-or-later
#define TIMING_SIM
#include "virtual_vita.h"
static int pass, sent_at_start;
static int sceTouchPeek(int port,SceTouchData *t,int n){return 1;}
static void response(int i){
    Channel *ch=&pad.ch[i];
    if(selected_ds){
        assert(dial_status()==D_HOST && !ch->requested);
        us+=(i==1 ? DS4_CONTROL_US : DS4_INPUT_US)-1;
        heartbeat=clock_us=us;service(clock_us);
        assert(!ch->requested);
        heartbeat=clock_us=++us;service(clock_us);
    }
    u8 id=ch->requested;
    assert(id && !ch->peer && !pad.armed && sent_count==sent_at_start);
    if(i==1)assert(!pad.ch[2].requested);
    else assert(state(&pad)&CONTROL);
    u8 r[]={3,id,8,0,0x43+i,0,0x78+i,0,1,0,1,0};
    r[1]++;
    assert(!claim(&pad,1,r,sizeof r));
    r[1]=id;
    inbound(1,r,sizeof r);
    assert(ch->requested==id && !ch->peer);
    r[8]=r[10]=0;
    inbound(1,r,sizeof r);
    assert(ch->peer==0x43+i&&!ch->requested&&ch->id);
    service(clock_us);
    inbound(1,(u8[]){4,18,4,0,0x78+i,0,0,0},8);
    inbound(1,(u8[]){5,ch->id,6,0,0x78+i,0,0,0,0,0},10);
    service(clock_us);
}
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    ++frame; assert(frame<1100);
    clock_us=us;
    c->timeStamp=us;
    if(active==RUNNING)service(clock_us);
    finish_stop();
    if(pass==5){
        if(frame==2)c->buttons=SCE_CTRL_SQUARE;
        if(frame==5)join();
        if(frame==7)c->buttons=SCE_CTRL_CROSS;
        if(frame==11)c->buttons=9;
        if(frame==15)c->buttons=SCE_CTRL_TRIANGLE;
        if(frame>=20&&frame<403)c->buttons=SCE_CTRL_TRIANGLE;
        if(frame>=410)c->buttons=9;
        return 1;
    }
    if(pass==0){
        if(frame==3){assert(scanning && !previous.set);join();}
        if(frame==5)c->buttons=SCE_CTRL_CROSS;
        if(frame==8)assert(pad.armed && !dial_calls);
        if(frame>=10)c->buttons=9;
        return 1;
    }
    if(frame==4){
        assert(!scanning && dial.once && previous.waiting && dial_calls==(unsigned)pass-1);
        assert(dispatch(RESUME_PC,generation,0)==-10);
        assert(dispatch(TARGET,987,0x45)==-10);
    }
    const int attempt=selected_ds ? 212 : 48;
    if(frame==attempt){
        assert(dial_calls==pass && last_a==123 && last_b==0x45 && !scanning);
        if(pass==1){
            assert(!linked && !echo.target);
            next_ev=(SceBtEvent){5,987,0x45};
            service(clock_us);
            assert(!linked && !echo.target && !other_lookups);
            next_ev=(SceBtEvent){5,123,0x45};
            service(clock_us);
        }
        if(pass==1||pass==2){
            assert(echo.target==(uintptr_t)&address && !pad.armed && !linked);
            if(pass==1){
                inbound(1,(u8[]){9,echo.request[1],0,0},4);
                service(clock_us);
                assert(echo.second && !linked);
                service(clock_us);
                assert(!linked && !pad.ch[1].requested);
                handle++;u8 wrong[]={9,echo.request[1],0,0};
                u8 f[]={handle,0x20,8,0,4,0,1,0,9,wrong[1],0,0};
                assert(rx(&other,f,sizeof f)==1);handle--;
                assert(!linked&&!echo.confirmed);
                inbound(1,(u8[]){9,echo.request[1],0,0},4);
            }else{
                u8 full[12];memcpy(full,echo.request,12);full[0]=9;
                inbound(1,full,12);
            }
            service(clock_us);
            assert(linked && !pad.armed && dial.phase==D_CTRL);
            inbound(1,(u8[]){2,55,4,0,0x19,0,0x68,0},8);
            assert(media_reply[1]==55 && !media_refusals && !pending);
            service(clock_us);
            assert(!media_reply[1] && media_refusals==1 && !pad.armed);
            response(1);response(2);
            assert(dial.phase==D_READY && !pad.armed);
            assert(dispatch(RESUME_PC,generation+1,0)==-10 && !enable);
        }else if(pass==3){
            assert(dial.phase==D_FAILED&&!dial.once&&!scanning);
            assert(!pad.armed && (u32)dial.code==0x802f0202u);
            c->buttons=SCE_CTRL_SQUARE;
        }else if(pass==4){
            assert(!scanning && !linked && !pad.armed);
            us+=DIAL_SEC*1000000u;
            heartbeat=us;service(us);finish_stop();
            assert(active==STOPPED&&!scanning);
        }
    }
    if(frame==attempt+4){
        if(pass<=2){
            assert(pad.armed && sent_count>sent_at_start && !dial.once);
            assert(dispatch(RESUME_PC,generation,0)==-10);
            c->buttons=SCE_CTRL_CROSS;
        }else if(pass==3)assert(scanning&&!previous.set);
    }
    if(frame==attempt+5 && pass<=2){
#ifdef DS_SIM
        assert(ds_len==11&&ds_wire[6]==0x28);
#else
        assert(last_report.v[2]==1);
#endif
    }
    if(frame>=attempt+10)c->buttons=9;
    return 1;
}
int main(void){
    lookup=resolve_addr;bt_lock=enter_lock;bt_unlock=exit_lock;write_l2=fake_send;
    for(pass=0;pass<=4;pass++){
        assert(!active);
        // No resident previous link, peer object, or scan cache survives.
        memset(seen,0,sizeof seen);clear_previous();forget();last_good=(PC){0};
        frame=0;sent_at_start=sent_count;us=0xfffd7000u;handle=0x40+pass;
        page_result=pass==2?(int)0x802f020a:pass==3?(int)0x802f0202:0;
        assert(!run_app());
        assert(mock_pc.a==123&&mock_pc.b==0x45&&mock_pc.profile==selected_ds);
        assert(!linked && !active && !pad.armed);
        assert(disconnect_calls==(pass<3 ? pass+1 : 3));
    }
    // A user disconnects a working session, forgets the PC, then exits.
    // The final cleanup must not resurrect the consumed session result.
    pass=5;frame=0;us=0;
    assert(!run_app());
    assert(!valid_pc(mock_pc) && disconnect_calls==4);
    printf("OK %s: first consent, four cold starts, active HID, existing ACL, failed page, manual search, timeout, forget and no other host\n",selected_ds?"DS4":"HID");
}
