// SPDX-License-Identifier: GPL-3.0-or-later
#include "virtual_vita.h"
static int sceTouchPeek(int port,SceTouchData *t,int n){
    if(port==0&&frame>8&&frame<321){
        t->reportNum=1;t->report[0].x=960;t->report[0].y=544;
    }
    if(port==1&&(frame==322 || (frame>=339&&frame<348)||frame==352)){
        t->reportNum=1;t->report[0].x=30;t->report[0].y=180;
    }
    return 1;
}
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    ++frame;
    assert(frame<1200);
    c->timeStamp=us-(us%8000u);
    clock_us=us;
    if(active==RUNNING)service(clock_us);
    finish_stop();
    switch(frame){
    case 3:join();break;
    case 5:case 339:case 365:case 395:case 415:c->buttons=SCE_CTRL_CROSS;break;
    case 9:assert(is_neutral()&&pad.armed&&!scanning);break;
    case 322:assert(screen_dark && !vram[20][20]);c->buttons=0x2000|0x100|0x200|0x20;
        c->lx=0;c->ly=255;c->rx=255;c->ry=0;break;
    case 323:
        assert(last_report.v[2]==0x72 && last_report.v[4]==2);
        assert(!last_report.v[5] && last_report.v[6]==255 &&
               last_report.v[7]==255 && !last_report.v[8]);
        old_epoch=generation;
        next_ev=(SceBtEvent){6,123,0x45};
        assert(take());service(clock_us);
        assert(deferred.id==6);drop();
        service(clock_us);assert(!linked&&!pad.armed&&previous.waiting);
        assert(!pending&&keys==(8u<<16)&&sticks==CENTER&&!enable&&!scanning);
        break;
    case 324:
        assert(!screen_dark&&active==RUNNING&&remaining==RETURN_SEC);
        next_ev=(SceBtEvent){5,987,0x45};service(clock_us);
        break;
    case 327:
        handle=0x43;join();
        assert(!other_lookups&&dispatch(ARM,old_epoch,0)==-10);
        break;
    case 330:assert(!pad.armed&&opened==1&&armed==1);break;
    case 342:case 345:
        assert(is_neutral()&&pad.armed);break;
    case 350:c->lx=0;break;
    case 351:assert(last_report.v[5]==0);break;
    case 353:assert(last_report.v[2]==64);break;
    case 354:assert(is_neutral());break;
    case 355:
        close_channel(2);service(clock_us);
        assert(linked&&!pad.armed&&previous.waiting);
        break;
    case 357:open_channel(2);service(clock_us);break;
    case 358:c->buttons=SCE_CTRL_CROSS;break;
    case 359:
        // Channel changes between pressing and releasing X.
        close_channel(2);open_channel(2);service(clock_us);break;
    case 361:assert(!pad.armed&&!enable&&armed==2);break;
    case 369:assert(is_neutral()&&pad.armed&&armed==3);break;
    case 370:inbound(0x79,(u8[]){0x13},1);c->buttons=0x2000;break;
    case 371:assert(pad.suspended);c->buttons=0x2000;break;
    case 372:inbound(0x79,(u8[]){0x14},1);c->buttons=0x2000;break;
    case 373:assert(is_neutral()&&!pad.suspended);break;
    case 374:close_channel(1);service(clock_us);break;
    case 377:c->buttons=SCE_CTRL_SQUARE;break;
    case 379:
        assert(opened==2&&ended==1&&scanning&&!previous.set);
        memset(seen,0,sizeof seen);break;
    case 390:join();break;
    case 400:assert(pad.armed);fail_report=1;c->buttons=0x2000;break;
    case 402:assert(active==STOPPED&&(final_flags&TX_LOST));fail_report=0;break;
    case 405:c->buttons=SCE_CTRL_SQUARE;break;
    case 407:assert(opened==3&&ended==2&&scanning);join();break;
    case 418:assert(pad.armed);inbound(0x79,(u8[]){0x15},1);break;
    case 420:assert(!previous.set&&active==STOPPED&&(final_flags&UNPLUGGED));break;
    case 423:c->buttons=SCE_CTRL_TRIANGLE;break;
    default:break;
    }
    if(frame>=339&&frame<348)c->lx=0;
    if(frame>=430)c->buttons=9;
    return 1;
}
int main(void){
    lookup=resolve_addr;bt_lock=enter_lock;bt_unlock=exit_lock;write_l2=fake_send;
    us=0xfff90000u;
    assert(!run_app());
    assert(!screen_dark&&opened==3&&armed==5&&cleanup==1&&exited==1);
    assert(!disconnect_calls);
    puts("OK black frame: D-pad, both sticks, shoulders, face button and touch together");
    puts("OK app + driver: lost ACL under contention, dark screen wake, previous host only, cached HID, fresh consent");
    puts("OK single channel loss, stale X release, held touches and sticks, suspend, manual search, send failure, virtual unplug");
    // Open SDP does not imply a functioning gamepad. Verify both deadlines at wrap.
    active=RUNNING; scanning=1; scan_start=0xff000000u;
    final_flags=0;clear_previous();forget();
    linked=1;peer_tag=tx_tag=(uintptr_t)&address;peer_a=123;peer_b=0x45;
    pad.ch[0]=(Channel){.peer=0x43,.in=1,.out=1};
    heartbeat=clock_us=scan_start+90000000u-1;service(clock_us);
    assert(active==RUNNING&&remaining==1);
    heartbeat=++clock_us;service(clock_us);assert(active==STOPPING);
    finish_stop();
    active=RUNNING;previous.set=true;previous.a=123;previous.b=0x45;
    clock_us=0xff000000u;wait_previous();
    heartbeat=clock_us=previous.since+60000000u-1;service(clock_us);
    assert(active==RUNNING&&remaining==1&&!scanning);
    heartbeat=++clock_us;service(clock_us);assert(active==STOPPING);
    puts("OK incomplete SDP/HID and silent host cannot block indefinitely, 90/60 s deadlines across timer wrap");
    // Reconnect repeatedly on one boot across multiple 32-bit clock wraps.
    // Reuse the same opaque TX address and alternate ACL handles.
    finish_stop();
    for(unsigned i=0;i<256;i++){
        if(!i){
            final_flags=0;returns=0;active=RUNNING;
            heartbeat=scan_start=clock_us;scanning=1;
            begin_window(clock_us);
        }
        handle=0x40+(i%32);
        heartbeat=clock_us+=4000;
        join();
        assert(!enable&&!pad.armed&&linked);
        u32 stamp=generation;
        assert(dispatch(ARM,stamp,0)==0);
        service(clock_us);
        assert(is_neutral()&&pad.armed);
        assert(dispatch(POLL,poll_word(0x00080fffu,stamp-1u),0)>0);
        service(clock_us);
        assert(is_neutral()&&keys==(8u<<16)&&sticks==CENTER&&!scanning);
        assert(dispatch(POLL,poll_word(0x00080fffu,stamp),0)>0);
        service(clock_us);
        assert(last_report.v[2]==255&&last_report.v[3]==15);
        heartbeat=clock_us+=37300000;
        next_ev=(SceBtEvent){6,123,0x45};service(clock_us);
        assert(active==RUNNING&&!linked&&!pending&&!pad.armed&&previous.waiting);
        assert(!enable&&generation!=stamp);
    }
    assert(returns==256);
    puts("OK 256 reconnects, ACL reuse, old samples blocked, independent confirmations across time wraps");
    return 0;
}
