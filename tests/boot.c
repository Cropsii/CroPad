// SPDX-License-Identifier: GPL-3.0-or-later
// Run the actual eboot launcher. A single queued Classic frame is a flash,
// even if the native executable replaces the launcher immediately.
#define APP_SIM 1
#define LAUNCHER 1
#define ROAM_SIM 1
#include "sim.h"
#include "prefs_store.h"
#include "theme_boot.h"

static Prefs disk;
static int guard, force_classic, fail_exec, fail_save;
static int allocations, displays, attempts;
static bool save_config(Prefs p){
    if(fail_save)return false;
    disk=p;
    return true;
}
#define load_prefs() disk
#define store_prefs save_config
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    assert(!port && n==1 && frame<160);
    c->buttons=frame++ ? SCE_CTRL_SELECT|SCE_CTRL_START : force_classic;
    return 1;
}
static int sceTouchPeek(int port,SceTouchData *t,int n){return 1;}
static int sceAppMgrLoadExec(const char *path,void *args,void *opts){
    assert(!strcmp(path,NATIVE_SELF) && !args && !opts);
    assert(!allocations && !displays && !guard && !force_classic);
    attempts++;
    return fail_exec ? -1 : 0;
}
static int display(const SceDisplayFrameBuf *out){
    assert(out->base==vram && frame_has_content(out->base,out->width,out->height,out->pitch));
    displays++;
    return 0;
}
#undef sceKernelAllocMemBlock
#undef sceDisplaySetFrameBuf
#define sceKernelAllocMemBlock(...) (++allocations)
#define sceDisplaySetFrameBuf(fb,mode) display(fb)

// No driver load, session creation or recovery write is allowed at boot.
typedef struct {int size;unsigned version;} SceKernelFwInfo;
typedef struct {int st_size,st_mode;} SceIoStat;
static const struct {const char *file;} log_mounts[]={{"log"}};
#define SESSION_DIR "ux0:data"
#define SESSION_PATH SESSION_DIR "/CroPad-024-running"
#define SCE_S_ISREG(x) 1
#define sceIoGetstat(...) IO_NOT_FOUND
#define check_session(issue) guard
#define launcher_session(issue,start) guard
#undef begin_session
#define begin_session(issue) (abort(),-1)
#define reset_session(issue) (abort(),-1)
#define file_problem(...) STORAGE_ERROR
#define _vshSblGetSystemSwVersion(...) (abort(),-1)
#define taiLoadKernelModule(...) (abort(),-1)
#define taiStartKernelModule(...) (abort(),-1)
#define main run_launcher
#include "../src/app.c"
#undef main

static void boot(int theme,int expected_exec,int expected_display,int saved){
    disk=defaults;
    disk.item[THEME]=theme;
    disk.item[LANGUAGE]=RUSSIAN;
    disk.wave=3;
    allocations=displays=attempts=exited=frame=0;
    assert(!run_launcher());
    assert(attempts==expected_exec && displays==expected_display);
    assert(allocations==displays && exited==displays);
    assert(disk.item[THEME]==saved && disk.item[LANGUAGE]==RUSSIAN && disk.wave==3);
}
int main(void){
    boot(VITA_THEME,1,0,VITA_THEME);
    boot(VITA_PREVIEW,1,0,CLASSIC_THEME);
    puts("OK first and confirmed Vita launches skip Classic VRAM and display");
    boot(CLASSIC_THEME,0,1,CLASSIC_THEME);
    force_classic=SCE_CTRL_LTRIGGER;
    boot(VITA_THEME,0,1,CLASSIC_THEME);
    force_classic=0;
    guard=LOCK_HELD;
    boot(VITA_THEME,0,1,CLASSIC_THEME);
    guard=0;
    fail_exec=1;
    boot(VITA_THEME,1,1,CLASSIC_THEME);
    fail_exec=0;
    fail_save=1;
    boot(VITA_PREVIEW,0,1,VITA_PREVIEW);
    puts("OK Classic, L bypass, recovery, failed native exec and failed trial save show Classic");
    return 0;
}
