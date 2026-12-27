// SPDX-License-Identifier: GPL-3.0-or-later
// Run the live app and driver together, including the native main/controls
// handoff. The host supplies the Vita API and ticks, not the shutdown logic.
#define ROAM_SIM 1
#define TIMING_SIM 1
#include "sim.h"
#include "vita_ime.h"
enum { RETRY, QUIT_OFF, STUCK, FOREIGN_GUARD, NEW_SEARCH, PAGE_BURST, GYRO,
       LATE_STOP, POLL_ERROR, SCAN_ERROR, OPEN_ERROR, BUSY_DRIVER, AUTO_STOP };
static int scenario,guard=1,created;
static int new_guard(void){
    if(scenario==FOREIGN_GUARD)return LOCK_HELD;
    assert(!guard);guard=1;created++;return 0;
}
static int close_guard(void){
    assert(guard);guard=0;cleanup++;return 0;
}
#undef begin_session
#undef verify_session
#undef check_session
#undef end_session
#define begin_session(x) new_guard()
#define verify_session(x) (assert(guard),0)
#define check_session(x) (guard ? LOCK_HELD : 0)
#define end_session(x) close_guard()

#ifdef VITA_SIM
#define CROPAD_PAF 1
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include "paf_recorder.h"
typedef unsigned SceSize;
static pthread_t display_thread,controls_thread;
static atomic_bool render_due;
static int shutdowns,joined,thread_status,queued_touch=-1;
static int sampling,sampled_motion;
// Glints and game input must never acquire two simultaneous motion streams.
static int sample_motion(SceMotionSensorState *state){
    assert(sampling);
    sampled_motion++;
    state->accelerometer.x=0.25f;
    return 0;
}
#undef sceMotionStartSampling
#undef sceMotionStopSampling
#undef sceMotionGetSensorState
#define sceMotionStartSampling() (assert(!sampling),sampling=1,0)
#define sceMotionStopSampling() (assert(sampling),sampling=0)
#define sceMotionGetSensorState(ptr,n) sample_motion(ptr)
static int input_thread(SceSize size,void *arg);
static void *controls(void *arg){
    thread_status=input_thread(0,arg);
    return NULL;
}
// Synchronize at each simulated sleep so scheduling cannot hide a late
// frame or race the virtual clock. No wall-clock delays in the test.
static void delay(u32 dt){
    if(pthread_equal(pthread_self(),display_thread)){sched_yield();return;}
    us+=dt;
    assert(!atomic_exchange(&render_due,true));
    while(atomic_load(&render_due))sched_yield();
}
static int join_controls(int *status){
    assert(shutdowns==1 && !joined);
    atomic_store(&render_due,false);
    assert(!pthread_join(controls_thread,NULL));
    *status=thread_status;joined=1;return 0;
}
static int get_fb(SceDisplayFrameBuf *fb){
    memset(vram,0x55,sizeof vram);vram[0][0]=0;
    *fb=(SceDisplayFrameBuf){.base=vram,.width=960,.height=544,.pitch=960};
    return 0;
}
#undef sceKernelDelayThread
#undef sceKernelExitProcess
#define sceKernelDelayThread(t) delay(t)
#define sceKernelCreateThread(...) 1
#define sceKernelStartThread(...) pthread_create(&controls_thread,NULL,controls,NULL)
#define sceKernelWaitThreadEnd(tid,status,timeout) join_controls(status)
#define sceKernelExitProcess(x) do {assert(pthread_equal(display_thread,pthread_self()) && joined && !(x));exited++;} while(0)
#define sceAppMgrLoadExec(...) (assert(0),-1)
#define sceDisplayGetFrameBuf(out,mode) get_fb(out)
int native_event(int current){
    int id=queued_touch;queued_touch=-1;
    return current==PAGE_SETTINGS || current==PAGE_LINK ? id : -1;
}
void native_shutdown(void){
    assert(pthread_equal(display_thread,pthread_self()));
    assert(!shutdowns && !exited);
    assert(guard==(scenario==STUCK));
    if(scenario==RETRY)assert(page==PAGE_PLAY);
    if(scenario==QUIT_OFF || scenario==PAGE_BURST)assert(page==PAGE_SETTINGS);
    shutdowns++;
}
int native_run(NativeFrame paint,NativeStage stage){
    while(!shutdowns){
        while(!atomic_load(&render_due))sched_yield();
        paint(NULL);
        if(!shutdowns)atomic_store(&render_due,false);
    }
    int before=pages_drawn;
    paint(NULL);paint(NULL);
    assert(before==pages_drawn && shutdowns==1);
    return 0;
}
#endif
#include "virtual_vita.h"
static int sceTouchPeek(int port,SceTouchData *t,int n){return 1;}
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    ++frame; assert(frame<1600);
    clock_us=us;
    c->timeStamp=us;
    if(active==RUNNING)service(clock_us);
    if(frame==1)return 1;
    if(scenario==AUTO_STOP){
        if(frame==3){assert(guard && !cleanup && ended==1);mock_idle_timeout=0;}
        if(frame>=80){
            assert(!guard && cleanup==1 && ended==1 && !created && !scanning);
            c->buttons=9;
        }
        return 1;
    }
    if(scenario==LATE_STOP){
        if(frame<=3)assert(guard && !cleanup && opened==1 && active==STOPPING);
        if(frame==3){
            mock_idle_timeout=0;
#ifdef VITA_SIM
            assert(page==PAGE_LINK && strstr(captions[W_search],"Check"));
            queued_touch=W_search;
#else
            c->buttons=SCE_CTRL_CROSS;
#endif
        }
        if(frame==5){
            assert(!guard && cleanup==1 && active==STOPPED);
            mock_bt_config=0;
            c->buttons=SCE_CTRL_START;
        }
        if(frame>=8){assert(guard && opened==2 && scanning);c->buttons=9;}
        return 1;
    }
    if(scenario==OPEN_ERROR || scenario==BUSY_DRIVER){
        if(frame<=5){
            assert(!opened && !ended);
            if(frame==2){mock_open_error=0;mock_busy=1;c->buttons=SCE_CTRL_START;}
            if(frame==5){mock_busy=0;c->buttons=SCE_CTRL_START;}
        }
        if(frame>=8){assert(guard && opened==1 && scanning);c->buttons=9;}
        return 1;
    }
    if(scenario==POLL_ERROR || scenario==SCAN_ERROR){
        if(frame==2 && scenario==POLL_ERROR){
            assert(guard && scanning && opened==1);mock_poll_error=-112;
        }
        if(frame==4){
            assert(!guard && cleanup==1 && ended==1 && active==STOPPED);
            mock_scan_error=mock_poll_error=0;
#ifdef VITA_SIM
            assert(page==PAGE_SETTINGS && !strcmp(captions[W_footer2],"Retry"));
            queued_touch=W_footer2;
#else
            c->buttons=SCE_CTRL_START;
#endif
        }
        if(frame>=8){assert(scanning && opened==2 && guard);c->buttons=9;}
        return 1;
    }
    if(scenario==NEW_SEARCH){
        if(frame==2){
            assert(dial.once && !scanning);
            mock_bt_config=-102;c->buttons=SCE_CTRL_SQUARE;
        }
        if(frame==4){
            assert(!guard && opened==2 && ended==2 && valid_pc(mock_pc));
            mock_bt_config=0;c->buttons=SCE_CTRL_START;
        }
        if(frame>=7){assert(!dial.once && scanning && valid_pc(mock_pc));c->buttons=9;}
        return 1;
    }
    if(scenario==STUCK){
        assert(guard && !cleanup && opened==1);
        if(frame==3)c->buttons=SCE_CTRL_START;
        if(frame>=7)c->buttons=9;
        return 1;
    }
    if(frame==2){
        assert(!guard && cleanup==1 && ended==1 && !armed && !scanning);
    }
#ifdef VITA_SIM
    if(frame==3)assert(page==PAGE_SETTINGS && !strcmp(captions[W_footer2],"Retry"));
    if(scenario==GYRO){
        if(frame==3){
#ifdef DS_SIM
            assert(sampling && sampled_motion>0);c->buttons=SCE_CTRL_LTRIGGER;
#else
            assert(!sampling && !sampled_motion);c->buttons=SCE_CTRL_RTRIGGER;
#endif
        }
        if(frame==5){assert(!sampling && !atomic_load(&reflected));queued_touch=W_aux;}
        if(frame==7){assert(sampling && atomic_load(&reflected));c->buttons=SCE_CTRL_RTRIGGER;}
        if(frame==9){assert(!sampling && !atomic_load(&reflected));queued_touch=W_extra;}
        if(frame==11){assert(sampling);queued_touch=W_palette;}
        if(frame==13){assert(page==PAGE_COLORS);c->buttons=SCE_CTRL_SQUARE;}
        if(frame==15){assert(!sampling);c->buttons=SCE_CTRL_CIRCLE;}
        if(frame==17){assert(sampling);c->buttons=SCE_CTRL_LTRIGGER;}
        if(frame>=19){assert(!sampling);c->buttons=9;}
        return 1;
    }
    if(scenario==PAGE_BURST){
        // Navigate much faster than the former 220 ms transform. Check the
        // page actually consumed by the display before sending the next key.
        if(frame<3)return 1;
        int step=frame-3;
        if(step>=64*16){
            assert(page==PAGE_SETTINGS);
            c->buttons=SCE_CTRL_SELECT|SCE_CTRL_START;
            return 1;
        }
        switch(step%16){
        case 0:
            assert(page==PAGE_SETTINGS);
            if(step%32)queued_touch=W_footer0;
            else c->buttons=SCE_CTRL_CIRCLE;
            break;
        case 2:
            assert(page==PAGE_EDITOR);
            if(step==2)c->buttons=SCE_CTRL_RTRIGGER;
            break;
        case 4:c->buttons=SCE_CTRL_DOWN;break;
        case 6:c->buttons=SCE_CTRL_RIGHT;break;
        case 8:assert(page==PAGE_ICONS);c->buttons=SCE_CTRL_CIRCLE;break;
        case 10:assert(page==PAGE_EDITOR);c->buttons=SCE_CTRL_CIRCLE;break;
        case 12:assert(page==PAGE_SETTINGS);queued_touch=W_palette;break;
        case 14:assert(page==PAGE_COLORS);c->buttons=SCE_CTRL_CIRCLE;break;
        }
        return 1;
    }
#endif
    if(scenario==QUIT_OFF){c->buttons=9;return 1;}
    if(frame==3)c->buttons=SCE_CTRL_START;
    if(frame>=4 && frame<181){
#ifdef VITA_SIM
        queued_touch=W_footer2;
#endif
        return 0; // the OS took control while START was down
    }
    if(frame==184){
        assert(opened==1 && !guard && !created);
        mock_bt_config=-23; // system error reading the configuration
        c->buttons=SCE_CTRL_START;
    }
    if(scenario==FOREIGN_GUARD){
        if(frame>=188)c->buttons=9;
        return 1;
    }
    if(frame==187){
        assert(opened==2 && ended==2 && !guard && cleanup==2);
        mock_bt_config=0;
#ifdef VITA_SIM
        queued_touch=W_footer2;
#else
        c->buttons=SCE_CTRL_START;
#endif
    }
    if(frame==192){assert(scanning && guard && !armed);join();}
    if(frame==195)c->buttons=SCE_CTRL_CROSS;
    if(frame==202){assert(pad.armed && !disconnect_calls);c->buttons=9;}
    if(frame==209)c->buttons=SCE_CTRL_START;
    if(frame>=224){
        assert(pad.armed && guard);
        c->buttons=9;
    }
    return 1;
}
int main(int argc,char **argv){
    assert(argc==2);scenario=atoi(argv[1]);
    lookup=resolve_addr;bt_lock=enter_lock;bt_unlock=exit_lock;write_l2=fake_send;
    us=UINT32_MAX-900000u;
    mock_bt_config=-102;
    mock_idle_timeout=scenario==STUCK || scenario==LATE_STOP || scenario==AUTO_STOP;
    if(scenario>=POLL_ERROR && scenario!=AUTO_STOP)mock_bt_config=0;
    if(scenario==SCAN_ERROR)mock_scan_error=-119;
    if(scenario==OPEN_ERROR)mock_open_error=-101;
    if(scenario==BUSY_DRIVER)mock_busy=1;
    if(scenario==NEW_SEARCH){mock_pc=(PC){123,0x45,load_prefs().ds};mock_bt_config=0;}
#ifdef VITA_SIM
    display_thread=pthread_self();
#endif
    assert(!run_app() && exited==1);
#ifdef VITA_SIM
    assert(!sampling && !atomic_load(&reflected));
#ifdef DS_SIM
    if(scenario==RETRY || scenario==PAGE_BURST || scenario==GYRO)assert(sampled_motion>0);
#else
    if(scenario!=GYRO)assert(!sampled_motion);
#endif
#endif
    if(scenario==RETRY){
        assert(opened==3 && ended==3 && created==2 && cleanup==3);
        assert(armed==1 && disconnect_calls==1 && valid_pc(mock_pc) && sent_count>0);
    }else if(scenario==NEW_SEARCH){
        assert(opened==3 && ended==3 && created==1 && cleanup==2 && !armed);
    }else if(scenario==LATE_STOP || scenario==POLL_ERROR || scenario==SCAN_ERROR){
        assert(opened==2 && ended==2 && created==1 && cleanup==2);
    }else if(scenario==OPEN_ERROR || scenario==BUSY_DRIVER){
        assert(opened==1 && ended==1 && created==(scenario==OPEN_ERROR) && cleanup==created+1);
    }else{
        assert(opened==1 && !created && !armed && !disconnect_calls);
        assert(cleanup==(scenario!=STUCK));
    }
    assert(guard==(scenario==STUCK));
    const char *names[]={"BT off twice, input loss, retry, play, short chord, connected exit",
        "quit with BT off","no retry or marker removal on shutdown timeout",
        "foreign marker blocks retry","manual search intent survives BT off",
        "64 rapid settings, profile, icon and palette cycles, then clean exit",
        "gyro button, touch, HID, DS4 and wave preview start/stop one motion stream",
        "late detach and in-app recovery without a second worker",
        "runtime error to settings and retry","scan error to settings and retry",
        "refused OPEN never stopped, retry only after idle","busy resident left alone until retry",
        "delayed shutdown returns to settings automatically with just one END"};
    printf("OK %s\n",names[scenario]);
}
