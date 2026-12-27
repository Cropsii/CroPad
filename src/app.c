// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef APP_SIM
#include <psp2/ctrl.h>
#include <psp2/motion.h>
#include <psp2/touch.h>
#include <psp2/display.h>
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/appmgr.h>
#ifdef LAUNCHER
#include <psp2/vshbridge.h>
#include <taihen.h>
#endif
#include "ui.h"
#include "startup_log.h"
#else
#include "../tests/sim.h"
#endif
#include "driver_init.h"
#include "pc_store.h"
#include "label_store.h"
#include "vita_ime.h"
#include "prefs_store.h"
#include "theme_boot.h"
#ifdef CROPAD_PAF
#include "paf_view.h"
static const bool native_active=true;
#else
static const bool native_active=false;
static SceDisplayFrameBuf fb;
static int video(StartupLog *log,const UI *first) {
    enum { VRAM_SIZE = 0x200000 };
    _Static_assert(sizeof screen <= VRAM_SIZE, "framebuffer too small");
    log_before(log, "VRAM_ALLOC");
    SceUID id = sceKernelAllocMemBlock("CroPadVRAM", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
                                       VRAM_SIZE, NULL);
    log_after(log, "VRAM_ALLOC", id, VRAM_SIZE);
    if (id < 0)
        return id;

    void *addr = NULL;
    log_before(log, "VRAM_BASE");
    int rc = sceKernelGetMemBlockBase(id, &addr);
    if (rc >= 0 && !addr)
        rc = -1;
    log_after(log, "VRAM_BASE", rc, 0);
    if (rc >= 0) {
        log_before(log, "VRAM_CLEAR");
        draw(*first);
        memcpy(addr,screen,sizeof screen);
        log_after(log, "VRAM_CLEAR", 0, sizeof screen);
        fb = (SceDisplayFrameBuf){.base = addr,
                                 .size = sizeof fb,
                                 .width = 960,
                                 .height = 544,
                                 .pitch = 960,
                                 .pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8};
        log_before(log, "DISPLAY_SET");
        rc = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
        log_after(log, "DISPLAY_SET", rc, 0);
    }
    if (rc < 0)
        sceKernelFreeMemBlock(id);
    return rc;
}

static void present(const UI *ui) {
    draw(*ui);
    memcpy(fb.base, screen, sizeof screen);
}
#endif
static u32 now(void) { return (u32)sceKernelGetSystemTimeWide(); }

#ifdef LAUNCHER
#include "launch.h"
#include "recovery.h"
#else
extern int cro141Call(int op, u32 b, u32 a);
#include "sensors.h"
static int get(int op) { return cro141Call(op, 0, 0); }

static int driver_ready(StartupLog *log, UI *u, bool *bound) {
    *bound = false;
    log_before(log, "GUARD_VERIFY");
    int rc = verify_session(&u->io);
    if (log_file_result(log, "GUARD_VERIFY", rc, u->io) < 0) {
        u->io = log->error;
        return STORAGE_ERROR;
    }
    if (rc < 0)
        return rc;
    if (log_before(log, "BRIDGE_ABI") < 0) {
        u->io = log->error;
        return STORAGE_ERROR;
    }
    int abi = get(ABI);
    rc = abi == DRIVER_ABI ? 0 : abi < 0 ? abi : -120;
    if (log_after(log, "BRIDGE_ABI", rc, (unsigned)abi) < 0) {
        u->io = log->error;
        return STORAGE_ERROR;
    }
    if (rc < 0)
        return rc;
    if (log_before(log, "BRIDGE_IDLE") < 0) {
        u->io = log->error;
        return STORAGE_ERROR;
    }
    int idle = get(IDLE);
    rc = idle == 1 ? 0 : idle < 0 ? idle : -117;
    if (log_after(log, "BRIDGE_IDLE", rc, (unsigned)idle) < 0) {
        u->io = log->error;
        return STORAGE_ERROR;
    }
    *bound = rc == 0;
    return rc;
}

static void save_window(StartupLog *log) {
    log_after(log,"WINDOW_ROUTE",get(ROUTE),(unsigned)get(FIRST_PSM));
    log_after(log,"TX_PRESSURE",get(TX_BUSY_COUNT),(unsigned)get(TX_RECOVERED));
    log_after(log,"CHANNEL_RETRIES",get(CHANNEL_RETRIES),0);
    log_after(log,"LINK_RETURNS",get(RETURNS),(unsigned)get(LASTERR));
}
// Read the immutable result only after the worker has detached. The four
// slices avoid interpreting an address word as an error. Never log the address.
static bool finish_pc(StartupLog *log,PC *saved,unsigned profile){
    int status=get(SAVED_STATE);
    log_after(log,"RETURN_RESULT",get(DIAL_CODE),(unsigned)get(DIAL_STATUS));
    if(status==0)return true;
    if(status!=1 && status!=2)return false;
    int a=get(ADDR_LO),b=get(ADDR_HI),c=get(ADDR2_LO),d=get(ADDR2_HI);
    if((a|b|c|d)<0)return false;
    PC next={(u32)a|((u32)b<<16),(u32)c|((u32)d<<16),profile};
    if(!valid_pc(next))return false;
    if(status==2){
        if(!same_pc(*saved,next))return true;
        next=(PC){0};
    }
    bool ok=save_pc(next);
    *saved=next;
    log_after(log,"PC_SAVED",ok?0:-1,(unsigned)status);
    return ok;
}
static int open_bluetooth(StartupLog *log, UI *u,PC saved,bool *started) {
    static const char *const steps[] = {
        [BT_CONFIG] = "BT_CONFIG",
        [BT_FIRMWARE] = "BT_FIRMWARE",
        [BT_TAI_MODULE] = "BT_TAI_MODULE",
        [BT_SEGMENTS] = "BT_SEGMENTS",
        [BT_LAYOUT] = "BT_LAYOUT",
        [BT_CALLBACK_CREATE] = "BT_CALLBACK_CREATE",
        [BT_CALLBACK_REGISTER] = "BT_CALLBACK_REGISTER",
        [BT_EVENTS_ONLY] = "BT_EVENTS_ONLY",
        [BT_HOOK] = "BT_HOOK",
        [BT_SCAN] = "BT_SCAN",
        [BT_COMMIT] = "BT_COMMIT",
    };
    if (log_before(log, "BT_OPEN") < 0)
        goto log_error;
    u32 battery=u->battery<0?0:u->battery>100?10:(u->battery+9)/10;
    int rc = cro141Call(OPEN,u->prefs.ds,battery|(scePowerIsBatteryCharging()>0?CHARGING:0));
    // No END on a refused OPEN, even if the driver was idle during preflight.
    *started=rc==0;
    if (log_after(log, "BT_OPEN", rc, 0) < 0)
        goto log_error;
    if (rc < 0)
        return rc;
    if(u->rejoin){
        if(log_before(log,"USE_SAVED_PC")<0)goto log_error;
        rc=cro141Call(TARGET,saved.a,saved.b);
        if(log_after(log,"USE_SAVED_PC",rc,0)<0)goto log_error;
        if(rc<0)return rc;
    }
    for (unsigned step = BT_CONFIG; step <= BT_COMMIT; ++step) {
        if (log_before(log, steps[step]) < 0)
            goto log_error;
        rc = cro141Call(INIT_RUN, step, 0);
        unsigned detail = 0;
        if (rc == 0) {
            u32 started = now();
            do {
                sceKernelDelayThread(5000);
                rc = get(INIT_RESULT);
            } while (rc == INIT_BUSY && now() - started < 5000000);
            detail = (unsigned)get(INIT_DETAIL);
            if (rc == INIT_BUSY)
                rc = -119;
        }
        if (log_after(log, steps[step], rc, detail) < 0)
            goto log_error;
        // Keep the actual configuration read error in the journal. Vita
        // sometimes returns a system error when its radio is switched off.
        if(step==BT_CONFIG && rc<0 && rc!=-119 && (u32)rc==detail)return -102;
        if (rc < 0)
            return rc;
    }
    return 0;
log_error:
    u->io = log->error;
    return STORAGE_ERROR;
}

static int stop_bluetooth(StartupLog *log,int mode) {
    log_before(log, "DRIVER_END");
    int rc = cro141Call(END,mode,0);
    log_after(log, "DRIVER_END", rc, 0);
    log_before(log, "DRIVER_IDLE");
    for (int i = 0; i < 200; ++i) {
        rc = get(IDLE);
        if (rc != 0)
            break;
        sceKernelDelayThread(10000);
    }
    if (rc >= 0 && rc != 1)
        rc = -117;
    if (log_after(log, "DRIVER_IDLE", rc, rc < 0 ? (unsigned)get(LASTERR) : 0) < 0 && rc == 1)
        return STORAGE_ERROR;
    if (rc==1 && mode!=END_CHANNELS)
        log_after(log,mode==END_RECONNECT ? "PC_RECONNECT" : "PC_DISCONNECT",
                  get(PC_DISCONNECT),(unsigned)get(MEDIA_REFUSALS));
    return rc == 1 ? 0 : rc;
}
static int release_guard(StartupLog *log,UI *u) {
    if(log_before(log,"GUARD_REMOVE")<0){
        u->io=log->error;
        return STORAGE_ERROR;
    }
    int rc=end_session(&u->io);
    log_file_result(log,"GUARD_REMOVE",rc,u->io);
    return rc;
}

// Keep ownership on timeout. Subsequent checks only read IDLE, without
// repeating END or stalling the UI for another two seconds.
static int finish_link(StartupLog *log,UI *u,PC *saved,bool *started,int mode) {
    if(u->err){
        if(get(IDLE)!=1)return -117;
        log_after(log,"DRIVER_IDLE_LATE",1,0);
    }else{
        int rc=stop_bluetooth(log,mode);
        if(rc)return rc;
    }
    *started=false;
    save_window(log);
    if(!finish_pc(log,saved,u->prefs.ds))u->record_error=true;
    return 0;
}

static void offline_settings(UI *u) {
    u->launch=1;
    u->menu=false;
    u->rejoin=false;
    u->dial=D_IDLE;
    u->dial_code=u->st=u->ready=0;
    u->feedback=0;
}
#endif

static bool store_settings(Prefs p, const LabelBank *bank, bool dirty) {
    return store_prefs(p) && (!dirty || store_labels(bank));
}

// Returns true only for a committed change. The draft stays out of the saved bank.
static bool edit_labels(LabelView *v, LabelBank *bank, bool ru, u32 pressed, bool done, int tapped) {
    int i=label_index(v->row-1,v->swaps);
    if (v->picking) {
        if (pressed&SCE_CTRL_CIRCLE) { v->picking=false; return false; }
        int page=v->cursor/ICON_PAGE,x=v->cursor%ICON_COLS,y=v->cursor%ICON_PAGE/ICON_COLS;
        if (pressed&SCE_CTRL_LTRIGGER) page=(page+ICON_PAGES-1)%ICON_PAGES;
        if (pressed&SCE_CTRL_RTRIGGER) page=(page+1)%ICON_PAGES;
        if (pressed&SCE_CTRL_LEFT) x=(x+ICON_COLS-1)%ICON_COLS;
        if (pressed&SCE_CTRL_RIGHT) x=(x+1)%ICON_COLS;
        if (pressed&SCE_CTRL_UP) y=(y+ICON_ROWS-1)%ICON_ROWS;
        if (pressed&SCE_CTRL_DOWN) y=(y+1)%ICON_ROWS;
        bool tap=tapped>=0 && tapped<ICON_PAGE;
        v->cursor=page*ICON_PAGE+(tap ? tapped : y*ICON_COLS+x);
        if (!tap && !done && !(pressed&(SCE_CTRL_CROSS|SCE_CTRL_SQUARE))) return false;
        v->picking=false;
        v->game.icon[i]=(pressed&SCE_CTRL_SQUARE) ? ICON_NONE : icon_grid[v->cursor].id;
        bank->games[v->slot-1]=v->game;
        return true;
    }
    if (v->typing) {
        if (pressed&SCE_CTRL_CIRCLE) { v->typing=false; return false; }
        if (done) {
            v->typing=false;
            if (!v->row) v->game.name=v->draft;
            else {
                v->game.action[i]=v->draft;
                if (i==LABEL_L2) v->game.active_item=0;
            }
            bank->games[v->slot-1]=v->game;
            return true;
        }
        int x=v->cursor%KEY_COLS, y=v->cursor/KEY_COLS;
        if (pressed&SCE_CTRL_LEFT) x=(x+KEY_COLS-1)%KEY_COLS;
        if (pressed&SCE_CTRL_RIGHT) x=(x+1)%KEY_COLS;
        if (pressed&SCE_CTRL_UP) y=(y+KEY_ROWS-1)%KEY_ROWS;
        if (pressed&SCE_CTRL_DOWN) y=(y+1)%KEY_ROWS;
        v->cursor=y*KEY_COLS+x;
        if (pressed&SCE_CTRL_LTRIGGER) v->uppercase=!v->uppercase;
        if (pressed&SCE_CTRL_RTRIGGER) v->russian=!v->russian;
        if (pressed&SCE_CTRL_SQUARE) erase_key(v);
        if (tapped>=0 && tapped<KEY_ROWS*KEY_COLS) v->cursor=tapped;
        if (tapped>=0 || (pressed&SCE_CTRL_CROSS)) type_key(v);
        return false;
    }
    if ((pressed&SCE_CTRL_CIRCLE) || done) { v->open=false; return false; }
    int step=(pressed&SCE_CTRL_LTRIGGER) ? -1 : (pressed&SCE_CTRL_RTRIGGER) ? 1 : 0;
    if (!v->slot && (pressed&SCE_CTRL_CROSS)) step=1;
    if (step) {
        bank->slot=(bank->slot+GAME_SLOTS+1+step)%(GAME_SLOTS+1);
        select_game(v,bank);
        v->row=0;
        return true;
    }
    if (pressed&SCE_CTRL_TRIANGLE) {
        v->swaps=next_layout(v->swaps,1);
        bank->swaps[v->slot]=v->swaps;
        return true;
    }
    if (!v->slot) return false;
    if (tapped>0 && tapped<=LABEL_BUTTONS) {
        v->row=tapped;
        pressed=SCE_CTRL_RIGHT;
    }
    if (pressed&SCE_CTRL_UP) v->row=(v->row+LABEL_BUTTONS)%(LABEL_BUTTONS+1);
    if (pressed&SCE_CTRL_DOWN) v->row=(v->row+1)%(LABEL_BUTTONS+1);
    i=label_index(v->row-1,v->swaps);
    if (pressed&SCE_CTRL_CROSS) {
        v->typing=true;
        v->cursor=0;
        v->russian=ru;
        v->draft=i<0 ? v->game.name : v->game.action[i];
        if (i==LABEL_L2 && v->game.active_item)
            strcpy(v->draft.s,action_text(&v->game,i,ru));
        v->uppercase=!v->draft.s[0];
        return false;
    }
    if (i<0) return false;
    if (pressed&SCE_CTRL_SQUARE) {
        v->game.icon[i]=ICON_NONE;
        v->game.action[i]=(Caption){0};
        if (i==LABEL_L2) v->game.active_item=0;
    } else if (pressed&(SCE_CTRL_LEFT|SCE_CTRL_RIGHT)) {
        v->picking=true;
        v->cursor=icon_cell(v->game.icon[i]);
        return false;
    } else return false;
    bank->games[v->slot-1]=v->game;
    return true;
}
static bool open_profiles(UI *u,u32 pressed){
    if(pressed!=SCE_CTRL_CIRCLE)return false;
    u->labels.open=true;
    u->labels.row=0;
    return true;
}
static void edit(UI *u,u32 pressed){
    if(pressed&SCE_CTRL_UP)u->row=(u->row+NROWS-1)%NROWS;
    if(pressed&SCE_CTRL_DOWN)u->row=(u->row+1)%NROWS;
    int dir=!!(pressed&(SCE_CTRL_RIGHT|SCE_CTRL_CROSS))-!!(pressed&SCE_CTRL_LEFT);
    if(u->row==LAYOUT)u->labels.swaps=next_layout(u->labels.swaps,dir);
    else if(dir)advance(&u->prefs,u->row,dir);
    if(pressed&SCE_CTRL_SQUARE){
        u8 mode=u->prefs.ds, language=u->prefs.item[LANGUAGE], theme=u->prefs.item[THEME], wave=u->prefs.wave;
        u->prefs=defaults;
        u->labels.swaps=0;
        u->prefs.item[LANGUAGE]=language;
        u->prefs.item[THEME]=theme;
        u->prefs.wave=wave;
        if(u->menu)u->prefs.ds=mode;
    }
    if(!u->menu && u->launch==1 && (pressed&SCE_CTRL_RTRIGGER))u->prefs.ds^=1;
    if(u->prefs.ds && (pressed&SCE_CTRL_LTRIGGER))u->prefs.gyro^=1;
}
typedef struct {u32 zones,f[2];bool center,screen,any;int x,y;} TouchSample;
#ifdef CROPAD_PAF
#include "paf_input.h"
#endif
static TouchSample read_panel(int port,int top,int bottom){
    SceTouchData data={0};
    TouchSample sample={.x=-1,.y=-1};
    if(sceTouchPeek(port,&data,1)>0){
        for(unsigned i=0;i<data.reportNum&&i<SCE_TOUCH_MAX_REPORT;i++){
            int x=data.report[i].x,y=data.report[i].y;
            sample.zones|=touch_zone(x,y,top,bottom);
            if(port==SCE_TOUCH_PORT_FRONT){
                sample.any=true;
                sample.f[0]|=soft_at(x,y);
                u32 point=touch_at(x,y,data.report[i].id);
                if(point && !(sample.f[0]&TOUCH_BITS))sample.f[0]|=point;
                else if(point && !sample.f[1])sample.f[1]=point;
                if(data.reportNum==1){
                    sample.x=x/2;
                    sample.y=y/2;
                    sample.center=center_hit(x,y);
                    sample.screen=ds_screen_key(x,y);
                }
            }
        }
    }
    return sample;
}
#ifdef CROPAD_PAF
#include "paf_runtime.h"
static int app_loop(void) {
#else
#ifndef LAUNCHER
static void set_display(bool dark){
    if(dark)memset(fb.base,0,sizeof screen);
    else sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}
#include "render.h"
#endif
int main(void) {
#endif
    StartupLog log = {
#ifdef LAUNCHER
        .phase = "SAFE",
#else
        .phase = "LIVE",
#endif
        .started = sceKernelGetSystemTimeWide()
    };
#ifdef LAUNCHER
    // Keep only a bounded journal. Never rotate it while a session marker exists.
    FileIssue prior={0};
    if(!check_session(&prior)){
        for(unsigned i=0;i<sizeof log_mounts/sizeof *log_mounts;i++){
            SceIoStat st={0};
            if(sceIoGetstat(log_mounts[i].file,&st)>=0&&SCE_S_ISREG(st.st_mode)&&st.st_size>262144)
                sceIoRemove(log_mounts[i].file);
        }
    }
#endif
    log_before(&log, "MAIN");

    UI u = {.a = CENTER, .b = 8u << 16, .prefs=load_prefs()};
#ifdef LAUNCHER
    Hold reset_key = {0};
    u.launch = 1;
    log_before(&log, "GUARD_CHECK");
    if (check_session(&u.io)==LOCK_HELD && recover_100(sceKernelGetSystemTimeWide())) {
        log_after(&log,"OLDLIB_ARCHIVED",0,0);
    }
    u.notice=launcher_session(&u.io,false);
    log_file_result(&log, "GUARD_CHECK", u.notice, u.io);
    if(u.notice==LOCK_HELD){u.err=LOCK_HELD;u.notice=0;}
#ifndef CROPAD_PAF
    // Let native.self present the first frame. Even one Classic buffer
    // queued for the next vblank is visible while PAF initializes.
    SceCtrlData boot={0};
    bool force=sceCtrlPeekBufferPositive(0,&boot,1)>0 && (boot.buttons&SCE_CTRL_LTRIGGER);
    if(try_native(&u.prefs,u.err!=0,force,store_prefs,&u.record_error)){
        log_before(&log,"PAF_EXEC");
        int exec_rc=sceAppMgrLoadExec(NATIVE_SELF,NULL,NULL);
        if(exec_rc==0)return 0;
        log_after(&log,"PAF_EXEC_RETURN",exec_rc,0);
        u.prefs.item[THEME]=CLASSIC_THEME;
        if(!store_prefs(u.prefs))u.record_error=true;
    }
#endif
#else
    u.launch = 3;
    bool bound = false,guard_held=true;
#endif

    LabelBank bank;
    load_labels(&bank);
    select_game(&u.labels,&bank);
    bool labels_dirty=false, touched=false;
    PC saved=load_pc();
    u.saved=valid_pc(saved)&&saved.profile==u.prefs.ds;
    Hold clear_host={0};
    bool clearing=false;
#ifndef CROPAD_PAF
    if(video(&log,&u)<0)return 1;
#endif
    SceKernelSystemSwVersion sw = {.size = sizeof sw};
    log_before(&log, "APP_FIRMWARE");
    int rc = sceKernelGetSystemSwVersion(&sw);
    log_after(&log, "APP_FIRMWARE", rc, sw.version);
    u.fw = sw.version;

    log_before(&log, "CTRL_MODE");
    rc = sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    log_after(&log, "CTRL_MODE", rc, 0);
    log_before(&log, "TOUCH_START");
    rc = sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
    log_after(&log, "TOUCH_START", rc, 0);
    bool touch_enabled = rc >= 0;
    SceTouchPanelInfo pi = {0};
    if (touch_enabled) {
        log_before(&log, "TOUCH_INFO");
        rc = sceTouchGetPanelInfo(SCE_TOUCH_PORT_BACK, &pi);
        log_after(&log, "TOUCH_INFO", rc, 0);
    }
    if (pi.maxAaY <= pi.minAaY) {
        pi.minAaY = 108;
        pi.maxAaY = 889;
    }

    u.no_back=!touch_enabled;
    u.no_front=sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START)<0;
    log_before(&log, "BATTERY_FIRST");
    u.battery = scePowerGetBatteryLifePercent();
    log_after(&log, "BATTERY_FIRST", u.battery, 0);
#ifndef LAUNCHER
    u.notice = driver_ready(&log, &u, &bound);
    if(u.notice)offline_settings(&u);
    DisplayMode display={0};
    Sensors motion={0};
    bool lock_touch=true,charging=scePowerIsBatteryCharging()>0;
    bool swallow=true;
    bool auto_open=bound,new_search=false;
    bool confirm=false;
    u32 blocked_zones=0,blocked_sticks=~0u,observed=0,confirm_generation=0;
    Shortcut shortcut={0};
    unsigned busy_count=0, max_tx=0, ever=0, max_ch=0, max_sdp=0, arm_retries=0;
    int arm_result=0, arm_count=0;
    bool session_started = false;
    Meter meter = {0};
    Tap retry = {0};
    u32 delivered = 8u << 16;
    Pace pace = {0};
    u32 stats = 0,stop_check=0;
    bool last_dark = false;
#endif
    u32 last=~0u;
#if defined(CROPAD_PAF) && defined(LAUNCHER)
    // Suppress only buttons already held before the menu became visible.
    SceCtrlData initial={0};
    if(sceCtrlPeekBufferPositive(0,&initial,1)>0)last=initial.buttons;
#endif
    log_before(&log, "FIRST_FRAME");
#ifdef CROPAD_PAF
    if(!paf_start(&u,&log))return classic_return(&log,u.prefs,-2);
    log_after(&log,"DISPLAY_THREAD",0,1);
#else
    present(&u);
#ifndef LAUNCHER
    int thread_status = start_painter();
    log_after(&log, "DISPLAY_THREAD", thread_status, 0);
#endif
#endif
    log_after(&log, "FIRST_FRAME", 0, 0);
    log_after(&log, "MAIN", 0, 0);

#ifdef CROPAD_PAF
    publish(&u,false);
    MenuTilt tilt={0};
    ListRepeat repeat={0};
    bool palette_armed=false;
#endif
    UI shown = u;
    u32 paint=0, battery_at=now();
    Hold exit_key={0};
    bool first_ctrl=true, start_down=false;
    unsigned no_input=0;
    while (1) {
#ifdef CROPAD_PAF
        if(atomic_load(&paf_state)==PAF_FAILED){u.prefs.item[THEME]=CLASSIC_THEME;break;}
#endif
        u32 t = now();
        SceCtrlData c = {.lx = 128, .ly = 128, .rx = 128, .ry = 128};
        if (first_ctrl)
            log_before(&log, "CTRL_FIRST");
        int sampled = sceCtrlPeekBufferPositive(0, &c, 1);
        if (first_ctrl) {
            log_after(&log, "CTRL_FIRST", sampled, 0);
            first_ctrl = false;
        }
        // The system can own the controller while its keyboard is visible.
        // Keep pumping IME events and neutral game reports in that case.
        if (sampled<1 && u.labels.native) {
            c=(SceCtrlData){.lx=128,.ly=128,.rx=128,.ry=128};
            sampled=1;
        }
        if (sampled < 1) {
            // System settings can take the pad for longer than a game can
            // tolerate. Discard half-finished shortcuts across that gap.
            start_down=clearing=false;
            clear_host=exit_key=(Hold){0};
            u.hold=0;
            last=~0u;
            touched=true;
#ifdef CROPAD_PAF
            tilt_step(&tilt,false,t);
            repeat=(ListRepeat){0};
            palette_armed=false;
            native_event(page_for(&u));
#endif
#ifdef LAUNCHER
            reset_key = (Hold){0};
#else
            sensors_step(&motion,false,t);
            if(!u.launch&&!u.err){
                cro141Call(POLL,poll_word(8u<<16,observed),CENTER);
                confirm=false;swallow=true;
                blocked_sticks=~0u;
                blocked_zones=~0u;
                meter.active=false;
                retry=(Tap){0};
                lock_touch=true;
                delivered=8u<<16;
                u.rates=(Rates){0};
                shortcut=(Shortcut){0};
            }
#endif
            if(u.launch!=1 && !u.err && ++no_input>=125)break;
            sceKernelDelayThread(4000);
            continue;
        }
        no_input=0;
        TouchSample back={0},front={0};
        if(!u.no_back)back=read_panel(SCE_TOUCH_PORT_BACK,pi.minAaY,pi.maxAaY);
        if(!u.no_front)front=read_panel(SCE_TOUCH_PORT_FRONT,0,1087);
        u32 pressed=c.buttons&~last;
        last=c.buttons;
        const u32 combo=SCE_CTRL_SELECT|SCE_CTRL_START;
        bool exiting=(c.buttons&combo)==combo;
        bool short_combo=exit_key.down&&!exiting;
        if(held_for(&exit_key,exiting,t,1100000u))break;
        u.hold=exiting?(t-exit_key.since)/11000u:0;
        bool start_tap=start_down&&!c.buttons;
        if(c.buttons!=SCE_CTRL_START)start_down=false;
        else if((pressed&SCE_CTRL_START)&&!short_combo)start_down=true;
        bool editing=u.labels.open;
        bool surface=!u.err && (u.launch==1 || u.menu) && !exiting && !short_combo;
        int tap=-1;
#ifdef CROPAD_PAF
        u.wave_x=surface && front.any ? front.x+1 : 0;
        u.wave_y=surface && front.any ? front.y+1 : 0;
        int id=native_event(page_for(&u));
        if(c.buttons || short_combo || start_tap)id=-1;
        bool select_tap=palette_select(&palette_armed,c.buttons,pressed,surface && !editing && !u.coloring);
        if(surface && palette_action(&u,select_tap,id,pressed)) {
            repeat=(ListRepeat){0};
            surface=false;
            start_tap=false;
            pressed=0;
        } else {
            if(surface)pressed=list_input(&repeat,&u,c.buttons,pressed,t);
            else repeat=(ListRepeat){0};
            if(id>=0){
                repeat=(ListRepeat){0};
                pressed=widget_action(&u,id,&start_tap,&tap);
            }
        }
#endif
        if (surface) {
            if (editing) {
                if (!native_active && front.any && !touched && front.x>=0) {
                    if (u.labels.typing) tap=key_at(front.x,front.y);
                    else if (u.labels.picking) {
                        tap=icon_at(front.x,front.y);
                        if (front.y<76 && front.x<80) pressed|=SCE_CTRL_LTRIGGER;
                        if (front.y<76 && front.x>=405 && front.x<478) pressed|=SCE_CTRL_RTRIGGER;
                    } else tap=icon_row_at(front.x,front.y);
                }
                bool ru=u.prefs.item[LANGUAGE]==RUSSIAN;
                if(u.labels.native) {
                    int result=ime_step(&u.labels,start_tap,pressed&SCE_CTRL_CIRCLE);
                    if (result) labels_dirty |= edit_labels(&u.labels,&bank,ru,
                        result<0 ? SCE_CTRL_CIRCLE : 0,result>0,-1);
                    if(result) start_down=false;
                } else {
                    bool typing=u.labels.typing;
                    labels_dirty |= edit_labels(&u.labels,&bank,ru,pressed,start_tap,tap);
                    if(!typing && u.labels.typing && native_active) {
                        ime_start(&u.labels);
                        if (!u.labels.native) u.labels.typing=false;
                    }
                }
                // The editor owns these presses, including the START release.
                pressed=0;
                start_tap=false;
            } else if (!open_profiles(&u,pressed)) {
                edit(&u,pressed);
                if (bank.swaps[bank.slot]!=u.labels.swaps) {
                    bank.swaps[bank.slot]=u.labels.swaps;
                    labels_dirty=true;
                }
            }
        }
        touched=front.any;
        u.saved=valid_pc(saved)&&saved.profile==u.prefs.ds;
        if(!u.err && !u.labels.open && u.launch==1 && !u.menu && u.saved && pressed==SCE_CTRL_TRIANGLE)
            clearing=true;
        if(u.err || u.launch!=1 || !u.saved || c.buttons!=SCE_CTRL_TRIANGLE)clearing=false;
        if(held_for(&clear_host,clearing,t,1500000u)){
            if(save_pc((PC){0})){
                saved=(PC){0};u.saved=false;u.record_error=false;
            }else u.record_error=true;
            clearing=false;
        }
        if(clearing)u.hold=(t-clear_host.since)/15000u;
        u32 zones=touches(u.prefs,back.zones,front.zones);
        u.b=buttons(c.buttons,zones);
        u.a=sticks_for(u.prefs,c.lx,c.ly,c.rx,c.ry);
#ifdef LAUNCHER
        if (u.err == LOCK_HELD && u.launch == 1 &&
            reset_requested(&reset_key, c.buttons == SCE_CTRL_CROSS,
                            pressed == SCE_CTRL_CROSS, t, &u.hold)) {
            int result = reset_session(&u.io);
            log_file_result(&log, "SESSION_RESET", result, u.io);
            u.reset_error = result != 0;
            if (!result) u.err = 0;
            paint = 0;
        }
        if(!u.err&&start_tap){
            if(!store_settings(u.prefs,&bank,labels_dirty)){
                u.record_error=true;
                u.notice=STORAGE_ERROR;
            }else{
                u.record_error=false;
                labels_dirty=false;
                u.notice=0;
                u.launch=2;
                present(&u);
#ifdef CROPAD_PAF
                tilt_step(&tilt,false,t);
#endif
                int result=launcher_session(&u.io,true);
                if(!result)result=launch(&log,&u.io,&u.actual_fw);
                u.launch=1;
                if(!result)return 0;
                if(result==LOCK_HELD)u.err=result;
                else u.notice=result;
            }
        }
#else
        bool wake=false;
        bool check_stop=u.err && !exiting && !short_combo &&
                        (start_tap || pressed==SCE_CTRL_CROSS || t-stop_check>=250000u);
        bool restart=!u.err&&u.launch==1&&start_tap;
        if(restart){
            // This process already has the edited settings in memory. A
            // failed preference write can be retried on disconnect/exit.
            u.record_error=!store_settings(u.prefs,&bank,labels_dirty);
            if(!u.record_error)labels_dirty=false;
            u.notice=0;
            // A failed mount sync can leave the file already removed.
            if(guard_held && check_session(&u.io)==0)guard_held=false;
            if(!guard_held){
                u.notice=begin_session(&u.io);
                log_file_result(&log,"GUARD_CREATE",u.notice,u.io);
                guard_held=!u.notice;
            }
            if(guard_held)u.notice=driver_ready(&log,&u,&bound);
            if(u.notice)restart=false;
        }
        bool cancel=false;
        bool waiting=!u.err&&!u.launch&&!u.menu&&!exiting&&!short_combo&&
                     !swallow&&!(u.st&LIVE)&&!display.dark;
        if(!u.err&&!u.launch&&short_combo){
            if(display.dark)wake=true;
            else if(u.coloring)u.coloring=false;
            else if(editing) {
                ime_stop(&u.labels);
                u.labels.open=u.labels.typing=u.labels.picking=false;
            }
            else u.menu=!u.menu;
            if (!u.menu) stats=0; // Refresh DS4 feedback immediately on resume.
            swallow=true;
            confirm=false;
            paint=0;
        }else if(!u.err&&u.menu&&!exiting){
            if(start_tap){
                u.menu=false;
                stats=0;
                swallow=true;
                paint=0;
            }else if(pressed&SCE_CTRL_TRIANGLE)cancel=true;
        }else if(waiting){
            if(pressed&SCE_CTRL_TRIANGLE)cancel=true;
            else if(pressed&SCE_CTRL_SQUARE){restart=true;new_search=true;}
            else if(!u.ready && (pressed&SCE_CTRL_CROSS) &&
                    ((u.st&EXPIRED)||u.dial==D_FAILED||((u.st&RETURNING)&&!u.rejoin)))
                restart=true;
        }
        // Never install a second callback over a running or stopping one.
        if(cancel||(restart&&!u.launch)){
            u.menu=false;
            int mode=cancel ? END_PC : !new_search && can_reconnect_ds4(&u) ? END_RECONNECT : END_CHANNELS;
            u.err=finish_link(&log,&u,&saved,&session_started,mode);
            if(u.err)stop_check=now();
            if(!u.err){
                if(cancel){
                    new_search=false;
                    if(!store_settings(u.prefs,&bank,labels_dirty))u.record_error=true;
                    u.notice=release_guard(&log,&u);
                    guard_held=u.notice!=0;
                    bound=false;
                }
                offline_settings(&u);
                confirm=false;
                paint=0;
            }else restart=false;
        }
        if(auto_open||restart){
            auto_open=false;
            u.notice=0;
#ifdef CROPAD_PAF
            tilt_step(&tilt,false,t);
#endif
            u.launch=2;
            u.ready=u.st=u.scan=0;
            u.saved=valid_pc(saved)&&saved.profile==u.prefs.ds;
            u.rejoin=u.saved&&!new_search;
            u.dial=u.rejoin?D_START:D_IDLE;u.dial_code=0;
            u.remaining=u.rejoin?DIAL_SEC:SEARCH_SEC;
            u.feedback=0;
            lock_touch=true;
            log_after(&log,"DS4_PROFILE",u.prefs.ds,u.prefs.gyro);
            publish(&u,false);
            meter.active=false;
            u.rates=(Rates){0};
            stats=0;
            u.notice=open_bluetooth(&log,&u,saved,&session_started);
            u.launch=0;
            confirm=false;
            swallow=true;
            arm_retries=0;
            blocked_zones=zones;
            blocked_sticks=~0u;
            shortcut=(Shortcut){0};
            paint=0;
            if(!u.notice)new_search=false;
        }
        if (!u.launch && !u.err && !u.notice) {
            blocked_zones&=zones;
            if (swallow && !c.buttons && !u.menu) {
                swallow=false;
                blocked_zones=zones;
                blocked_sticks=~0u;
            }
            bool wait=confirm||exiting||u.menu||swallow||short_combo;
            bool mute=wait||!(u.st&LIVE)||(u.st&PAUSED);
            u32 digital=game_keys(&shortcut,c.buttons,mute,t);
            u32 input=mute?8u<<16:buttons(digital,zones&~blocked_zones);
            u32 analog=mute?CENTER:release_sticks(u.a,&blocked_sticks);
            // Gameplay indicators show only accepted controls, in Vita
            // positions. Keep the menu's input test live while paused.
            if(!u.menu){u.b=input;u.a=analog;}
            if(!mute)input=map_shoulders(input,u.labels.swaps);
            // Bind the press AND the release to the previously displayed link.
            if(!wait && u.ready && !(u.st&(LIVE|PAUSED)) && (pressed&SCE_CTRL_CROSS)){
                confirm=true;
                confirm_generation=observed;
                arm_retries=0;
            }
            unsigned profile=mute ? POLL_IDLE : POLL_FAST+u.prefs.item[RATE];
            // A busy bridge cannot accept a sample. Retain one missed press
            // until the next successful poll, never across a mute or link.
            if(mute)retry=(Tap){0};
            Tap retry_copy=retry;
            u32 outgoing=consume_tap(&retry_copy,input,t);
            u32 word=with_rate(poll_word(outgoing,observed),profile);
            if(mute)lock_touch=true;
            else if(!front.any)lock_touch=false;
            u.finger[0]=lock_touch?0:front.f[0];
            u.finger[1]=lock_touch?0:front.f[1];
            if(u.prefs.ds && !mute)send_extra(&u,&motion,observed,charging);
            int st=cro141Call(POLL,word,analog);
            if(st==POLL_BUSY){
                ++busy_count;
                if(!mute)capture_tap(&retry,delivered,input,t);
            }else if(st>=0){
                retry=(Tap){0};
                delivered=outgoing;
                int old=u.st;
                u32 current=((u32)st>>GENERATION_SHIFT)&GENERATION_MASK;
                u.st=st&FLAG_MASK;
                ever|=(unsigned)u.st;
                if(old!=u.st)paint=0;
                if(observed!=current||((old^u.st)&(PAUSED|EXPIRED|LIVE))){
                    confirm=false;
                    meter.active=false;
                    delivered=8u<<16;
                    lock_touch=true;
                    u.feedback=0;
                    u.finger[0]=u.finger[1]=0;
                    u.rates=(Rates){0};
                    stats=0;
                    blocked_zones=zones;
                    blocked_sticks=~0u;
                    shortcut=(Shortcut){0};
                    swallow=c.buttons!=0;
                }
                observed=current;
            }else{
                u.notice=st;
                log_after(&log,"BT_RUNTIME",st,0);
            }
            u.ready=(u.st&(CONTROL|INTERRUPT|LINK))==(CONTROL|INTERRUPT|LINK);
            if(u.menu||exiting||u.notice||!u.ready||(u.st&(LIVE|PAUSED))||
               observed!=confirm_generation)confirm=false;
            // The released START on the saved-PC path is the consent. Only
            // the requested route can consume it. A later link needs new input.
            if(u.st&(LIVE|UNPLUGGED))u.rejoin=false;
            if(u.rejoin && u.ready && !c.buttons && !wait && !u.menu && !u.notice &&
               !(u.st&(LIVE|PAUSED)) && st!=POLL_BUSY && !confirm){
                arm_result=cro141Call(RESUME_PC,observed,0);
                if(arm_result==0){
                    u.rejoin=false;
                    blocked_zones=zones;blocked_sticks=~0u;++arm_count;
                }else if(arm_result==POLL_BUSY)++busy_count;
                else if(get(DIAL_STATUS)==D_FAILED)u.rejoin=false;
            }
            if(confirm&&!c.buttons&&st!=POLL_BUSY){
                arm_result=cro141Call(ARM,confirm_generation,0);
                if(arm_result==POLL_BUSY&&arm_retries++<60)++busy_count;
                else{
                    ++arm_count;
                    arm_retries=0;
                    blocked_zones=zones;
                    blocked_sticks=~0u;
                    confirm=false;
                }
            }
        }
        if(check_stop || (!u.launch && !u.err && u.notice)){
            u.err=session_started ? finish_link(&log,&u,&saved,&session_started,END_CHANNELS) : 0;
            if(u.err)stop_check=now();
            if(!u.err){
                if(bound && get(IDLE)==1){
                    int result=release_guard(&log,&u);
                    guard_held=result!=0;
                    if(result)u.notice=result;
                }
                bound=false;
                offline_settings(&u);
                confirm=false;
                retry=(Tap){0};
                start_down=false;
                paint=0;
            }
        }
        bool playing=!u.menu&&!u.err&&!u.launch&&(u.st&LIVE)&&!(u.st&PAUSED);
#ifdef CROPAD_PAF
        // Release the menu sensor before starting DS4 sampling, even if
        // the connection changes on the same tick as a menu dismissal.
        if(playing)tilt_step(&tilt,false,t);
#endif
        sensors_step(&motion,playing && u.prefs.ds && u.prefs.gyro &&
                     (u.feedback&0x1000000),t);
        u.sensor_error=motion.failed;
        if(display_step(&display,u.prefs,playing,u.prefs.ds?front.screen:front.center,wake,t)) paint=0;
        // These are cumulative driver counters. Query them at a lower rate
        // than the input path, including while the framebuffer is black.
        int tx=-1;
        if(session_started && !u.launch && !u.err) {
            if(!stats || t-stats>=125000u) {
                stats=t;
                if(u.prefs.ds && playing){
                    int feedback=get(DS_STATUS);
                    if(feedback>=0)u.feedback=(u32)feedback;
                }
                int v=get(COUNTS);
                if(v>=0)u.counts=v;
                if((u.counts&65535u)>max_ch)max_ch=u.counts&65535u;
                if(((unsigned)u.counts>>16)>max_sdp)max_sdp=(unsigned)u.counts>>16;
                if(!(u.st&LIVE)){
                    int ds=get(DIAL_STATUS);
                    if(ds>=0)u.dial=ds;
                    if(u.dial==D_FAILED)u.dial_code=get(DIAL_CODE);
                    u.scan=get(SCANRC);
                    v=get(REMAINING);
                    if(v>=0)u.remaining=v;
                }
                sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
            }
            if(playing && need_tx(&meter,t)){
                tx=get(REPORTS);
                if(tx>=0 && (unsigned)tx>max_tx)max_tx=(unsigned)tx;
            }
        }
        Rates sample=measure(&meter,playing,t,c.timeStamp,tx);
        if(!playing || sample.valid)u.rates=sample;
#endif
#ifdef CROPAD_PAF
        tilt_step(&tilt,!exiting && menu_motion(&u,page_for(&u)),t);
#endif
        if(t-battery_at>=5000000u) {
            u.battery=scePowerGetBatteryLifePercent();
            battery_at=t;
#ifndef LAUNCHER
            charging=scePowerIsBatteryCharging()>0;
#endif
        }
        // Never redraw identical scenes. During play the renderer sees
        // only the newest complete snapshot, at up to 30 fps.
#ifdef CROPAD_PAF
        // Submit a new cursor immediately, without waiting for the telemetry tick.
        if(page_for(&u)!=page_for(&shown) || u.draft_color!=shown.draft_color ||
           (surface && (u.row!=shown.row || u.labels.row!=shown.labels.row)))paint=0;
#endif
        if(!paint || t-paint>=33333u) {
            bool accepted=true;
            UI view=u;
            view.counts=view.tx=0;
            if(!u.menu && u.launch!=1 && !(u.st&LIVE)){
                view.b=8u<<16;
                view.a=CENTER;
            }
            bool changed=memcmp(&view,&shown,sizeof view)!=0;
#if defined(LAUNCHER) && defined(CROPAD_PAF)
            // A busy mailbox has not displayed this selection yet.
            if(changed)accepted=publish(&view,false);
#elif defined(LAUNCHER)
            if(changed)present(&view);
#else
            if(last_dark!=display.dark || (!display.dark && (changed || !paint))) {
                accepted=publish(&view,display.dark);
                if(accepted)last_dark=display.dark;
            }
#endif
            if(accepted){shown=view;paint=t;}
            else paint=0;
        }
#ifdef LAUNCHER
        u32 elapsed=now()-t;
        if(elapsed<8000u)sceKernelDelayThread(8000u-elapsed);
#else
        if(playing) {
            u32 interval=interval_us(POLL_FAST+u.prefs.item[RATE]);
            sceKernelDelayThread(sleep_until_next(&pace,t,now(),interval));
        }else{
            pace.period=0;
            u32 elapsed=now()-t;
            if(elapsed<4000u)sceKernelDelayThread(4000u-elapsed);
        }
#endif
    }
    ime_finish(&u.labels);
#ifdef CROPAD_PAF
    tilt_step(&tilt,false,now());
#endif
#ifndef LAUNCHER
    sensors_step(&motion,false,now());
    if (bound) {
        int final_tx=get(REPORTS);
        if(final_tx>0 && (unsigned)final_tx>max_tx)max_tx=final_tx;
        rc = session_started ? stop_bluetooth(&log,END_PC) : 0;
        // Persist after the worker stops. No disk sync on the input path.
        if (session_started) {
            save_window(&log);
            if(!rc && !finish_pc(&log,&saved,u.prefs.ds))u.record_error=true;
            log_after(&log,"HID_FLAGS",(int)ever,(unsigned)u.st);
            log_after(&log,"HID_CHANNELS",(int)max_ch,max_sdp);
            log_after(&log,"HID_ARM",arm_result,(unsigned)arm_count);
            log_after(&log,"HID_REPORTS",(int)max_tx,busy_count);
            log_after(&log,"INPUT_HZ",(int)meter.last.reads,meter.last.fresh);
            log_after(&log,"DS4_EXTENDED",!!(u.feedback&0x1000000),0);
            log_after(&log,"HID_HZ",(int)meter.last.sent,interval_us(POLL_FAST+u.prefs.item[RATE]));
            log_after(&log,"INPUT_GAP_US",(int)meter.worst,pace.overruns);
        }
        if (rc == STORAGE_ERROR)
            u.io = log.error;
        if (rc == 0)rc=release_guard(&log,&u);
        if (rc < 0) {
            u.err = rc;
            u.hold = 0;
            publish(&u,false);
            sceKernelDelayThread(2500000);
        }
    }
#endif
    if(!u.err&&(!store_settings(u.prefs,&bank,labels_dirty)||u.record_error)){
        u.record_error=true;
        u.labels.open=false;
        u.coloring=false;
        u.menu=true;
#ifndef LAUNCHER
        publish(&u,false);
#else
        present(&u);
#endif
        sceKernelDelayThread(1500000);
    }
#if !defined(LAUNCHER) && !defined(CROPAD_PAF)
    stop_painter();
#endif
    if(!u.no_front)sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_STOP);
    if (touch_enabled) {
        log_before(&log, "TOUCH_STOP");
        rc = sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_STOP);
        log_after(&log, "TOUCH_STOP", rc, 0);
    }
    log_after(&log, "EXIT", 0, 0);
#ifndef CROPAD_PAF
    sceKernelExitProcess(0);
#endif
    return 0;
}
