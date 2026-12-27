// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "frames.h"
#include "theme_boot.h"

// This code is linked only into native.self and live-paf.self. A stalled
// framework cannot block the controls thread or the next Classic launch.
enum { PAF_WAIT, PAF_START, PAF_READY, PAF_FAILED };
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
    Scene scene;
    static unsigned frames_drawn;
    static Wave wave;
    static WaveInput input;
    if(receive_frame(&scene)) {
        input=wave_input(&scene.ui,scene.dark ? PAGE_DARK : page_for(&scene.ui));
        if(scene.dark)native_page(PAGE_DARK);
        else {
            native_present(&scene.ui);
            if(scene.ui.menu || scene.ui.launch==1)list_rendered(&scene.ui);
        }
        if(!frames_drawn)frames_drawn=1;
    }
    // Motion continues while the controller is idle, independent of snapshots.
    if(atomic_load(&paf_state)==PAF_READY) {
        wave_frame(&wave,input,now());
        return;
    }
    if(atomic_load(&paf_state)!=PAF_START || !frames_drawn || ++frames_drawn<5)return;
    SceDisplayFrameBuf out={.size=sizeof out};
    if(sceDisplayGetFrameBuf(&out,SCE_DISPLAY_SETBUF_IMMEDIATE)>=0 &&
       out.pixelformat==SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 &&
       frame_has_content(out.base,out.width,out.height,out.pitch)) {
        // The wallpaper alone must never pass the startup visibility test.
        atomic_store(&paf_state,PAF_READY);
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
    // The launcher already saved Classic before dispatching a new trial.
    bool preview=u->prefs.item[THEME]!=VITA_THEME;
    if(preview)u->preview_seconds=PREVIEW_SECONDS;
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
    if(preview){
        ThemeTrial trial={.started=now()};
        for(;;){
            SceCtrlData c={0};
            bool valid=sceCtrlPeekBufferPositive(0,&c,1)>0;
            u32 time=now();
            native_event(PAGE_SETTINGS); // Ignore touch until physical confirmation.
            int step=trial_step(&trial,time,valid,c.buttons,SCE_CTRL_CROSS,SCE_CTRL_CIRCLE);
            if(step==TRIAL_BACK || atomic_load(&paf_state)==PAF_FAILED)return false;
            if(step==TRIAL_KEEP){
                if(!store_prefs(u->prefs))return false;
                u->preview_seconds=0;
                break;
            }
            int seconds_left=PREVIEW_SECONDS-(time-trial.started)/1000000u;
            if(seconds_left!=u->preview_seconds) {
                u->preview_seconds=seconds_left;
                publish(u,false);
            }
            sceKernelDelayThread(10000);
        }
    }
#endif
    return true;
}

static int app_loop(void);
static int input_thread(SceSize size,void *arg) {
    (void)size;(void)arg;
    int rc=app_loop();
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
    paf_stage("PAF_RETURN",rc);
    atomic_store(&paf_state,PAF_FAILED);
    // The controls thread owns Bluetooth teardown and process replacement.
    sceKernelWaitThreadEnd(tid,NULL,NULL);
    return rc;
}
