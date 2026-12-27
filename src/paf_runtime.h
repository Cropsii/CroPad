// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "frames.h"
#include "theme_boot.h"
#include "paf_effects.h"
#include "paf_tilt.h"

// This code is linked only into native.self and live-paf.self. A stalled
// framework cannot block the controls thread or the next Classic launch.
enum { PAF_WAIT, PAF_START, PAF_READY, PAF_EXIT, PAF_SHUTDOWN, PAF_DONE, PAF_FAILED };
static atomic_int paf_state;
static StartupLog paf_log={.phase="UI"};
static void paf_stage(const char *step,int result) {
    log_after(&paf_log,step,result,0);
}
static bool publish(const UI *ui,bool dark) {
    return submit_frame(ui,dark);
}
#ifdef LAUNCHER
static void present(const UI *ui) {
    publish(ui,false);
}
#endif
static void on_paf_frame(void *arg) {
    (void)arg;
    // The last input snapshot can still be queued. Stop touching widgets
    // before asking the framework to tear down the scene.
    int state=atomic_load(&paf_state);
    if(state==PAF_EXIT){
        atomic_store(&paf_state,PAF_SHUTDOWN);
        native_shutdown();
        return;
    }
    if(state>=PAF_SHUTDOWN)return;
    Scene scene;
    static unsigned frames_drawn;
    static Wave wave;
    static WaveInput input;
    static Effects effects;
    static int destination;
    static bool reflections;
    static u32 light;
    if(receive_frame(&scene)) {
        int next=scene.dark ? PAGE_DARK : page_for(&scene.ui);
        input=wave_input(&scene.ui,next);
        // Keep the 1.9.9 show/hide path. Never transform a PAF tree while
        // ListView replaces its cells. Only the background reacts to a turn.
        if(destination!=next && has_glints(destination) && has_glints(next) &&
           !(input.choice&WAVE_STILL))wave.pulse=1.0f;
        destination=next;
        reflections=menu_motion(&scene.ui,next);
        light=ds4_light(&scene.ui,destination);
        if(scene.dark)native_page(PAGE_DARK);
        else {
            native_present(&scene.ui);
            if(scene.ui.menu || scene.ui.launch==1)list_rendered(&scene.ui);
        }
        if(!frames_drawn)frames_drawn=1;
    }
    // Motion continues while the controller is idle, independent of snapshots.
    if(atomic_load(&paf_state)==PAF_READY) {
        u32 t=now();
        glint_frame(&effects,reflections ? atomic_load(&reflected) : 0);
        rim_frame(&effects,light,t);
        wave_frame(&wave,input,t);
        return;
    }
    if(atomic_load(&paf_state)!=PAF_START || !frames_drawn || ++frames_drawn<5)return;
    SceDisplayFrameBuf out={.size=sizeof out};
    if(sceDisplayGetFrameBuf(&out,SCE_DISPLAY_SETBUF_IMMEDIATE)>=0 &&
       out.pixelformat==SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 &&
       frame_has_content(out.base,out.width,out.height,out.pitch)) {
        // The wallpaper alone must never pass the startup visibility test.
        int starting=PAF_START;
        atomic_compare_exchange_strong(&paf_state,&starting,PAF_READY);
    }
}

static int classic_return(StartupLog *log,Prefs p,int reason) {
    p.item[THEME]=CLASSIC_THEME;
    bool saved=store_prefs(p);
    log_after(log,"PAF_FALLBACK",reason,saved);
#ifdef LAUNCHER
    // Do not loop into native.self if saving Classic failed.
    if(!saved)return -1;
    const char *path="app0:eboot.bin";
#else
    // No OPEN has occurred yet. The same session is still guarded.
    const char *path="app0:live.self";
#endif
    int rc=sceAppMgrLoadExec(path,NULL,NULL);
    log_after(log,"CLASSIC_RETURN",rc,0);
    return rc;
}

static bool paf_start(UI *u,StartupLog *log) {
#ifdef LAUNCHER
    // Classic remains on disk until the menu has presented a valid frame.
    bool first_launch=u->prefs.item[THEME]!=VITA_THEME;
#endif
    u->prefs.item[THEME]=VITA_THEME;
    if(!publish(u,false))return false;
    u32 start=now();
    atomic_store(&paf_state,PAF_START);
    while(atomic_load(&paf_state)!=PAF_READY){
        if(atomic_load(&paf_state)==PAF_FAILED || now()-start>=PAF_BOOT_US)return false;
        sceKernelDelayThread(10000);
    }
    log_after(log,"PAF_FRAME",0,now()-start);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
#ifdef LAUNCHER
    // Never consume menu events here. Circle and the Profiles touch target
    // must work on the first launch just as on subsequent launches.
    if(first_launch && !store_prefs(u->prefs))u->record_error=true;
#endif
    return true;
}

static int app_loop(void);
static int input_thread(SceSize size,void *arg) {
    (void)size;(void)arg;
    int rc=app_loop();
    // Bluetooth, session marker, IME and settings have all been handled.
    // Never call into PAF here, even when exiting from a blank screen.
    int state=atomic_load(&paf_state);
    while(state<PAF_EXIT && !atomic_compare_exchange_weak(&paf_state,&state,PAF_EXIT)){}
    // Keep an escape hatch if the display thread has completely stalled.
    for(int i=0;i<300;i++){
        if(atomic_load(&paf_state)>=PAF_DONE)return rc;
        sceKernelDelayThread(10000);
    }
    sceKernelExitProcess(rc);
    return rc;
}
int main(void) {
    paf_log.started=sceKernelGetSystemTimeWide();
    SceUID tid=sceKernelCreateThread("CroPadControls",input_thread,0x10000100,0x40000,0,0,NULL);
    if(tid<0 || sceKernelStartThread(tid,0,NULL)<0)
        return classic_return(&paf_log,load_prefs(),-1);
    // The controls thread has to submit the initial snapshot before Run.
    while(atomic_load(&paf_state)==PAF_WAIT)sceKernelDelayThread(1000);
    int rc=native_run(on_paf_frame,paf_stage);
    bool requested=atomic_load(&paf_state)==PAF_SHUTDOWN;
    atomic_store(&paf_state,requested ? PAF_DONE : PAF_FAILED);
    paf_stage(requested ? "PAF_SHUTDOWN" : "PAF_RETURN",rc);
    int status=rc;
    sceKernelWaitThreadEnd(tid,&status,NULL);
    sceKernelExitProcess(status);
    return status;
}
