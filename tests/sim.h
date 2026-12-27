#pragma once
// Host adapters for the actual live app loop, independent of the kernel mock.
#include "ui.h"
#include <assert.h>
#include <stdlib.h>
typedef int SceUID;
typedef struct {void *base;int size,width,height,pitch,pixelformat;} SceDisplayFrameBuf;
typedef struct {int size;unsigned version;} SceKernelSystemSwVersion;
typedef struct {int minAaY,maxAaY;} SceTouchPanelInfo;
typedef struct {int reportNum;struct {int x,y,id;} report[8];} SceTouchData;
typedef struct {uint64_t timeStamp;u32 buttons;int lx,ly,rx,ry;} SceCtrlData;
typedef struct {const char *phase;u32 started;FileIssue error;} StartupLog;
enum {SCE_CTRL_LTRIGGER=256,SCE_CTRL_RTRIGGER=512,SCE_CTRL_SELECT=1,SCE_CTRL_START=8,SCE_CTRL_UP=16,SCE_CTRL_RIGHT=32,SCE_CTRL_DOWN=64,SCE_CTRL_LEFT=128,
SCE_CTRL_TRIANGLE=4096,SCE_CTRL_CIRCLE=8192,SCE_CTRL_CROSS=16384,SCE_CTRL_SQUARE=32768,SCE_TOUCH_PORT_FRONT=0,SCE_TOUCH_PORT_BACK=1,
SCE_TOUCH_MAX_REPORT=8,SCE_TOUCH_SAMPLING_STATE_START,SCE_TOUCH_SAMPLING_STATE_STOP,
SCE_KERNEL_POWER_TICK_DEFAULT,SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND};
static u32 us;
static int frame,exited,ended,opened,armed,neutral_count,detected,cleanup;
static u32 vram[544][960];
#define sceKernelAllocMemBlock(...) 1
#define sceKernelGetMemBlockBase(id,p) (*(p)=vram,0)
#define SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 0
#define sceDisplaySetFrameBuf(...) 0
#define sceKernelFreeMemBlock(...) ((void)0)
#define sceKernelGetSystemTimeWide() us
#define sceKernelDelayThread(n) (us+=(n))
#define sceKernelGetSystemSwVersion(x) 0
#define sceCtrlSetSamplingMode(x) 0
#define sceTouchSetSamplingState(...) 0
#define sceTouchGetPanelInfo(...) 0
#define scePowerGetBatteryLifePercent() 72
#define scePowerIsBatteryCharging() 0
typedef struct {float x,y,z;} MotionVector;
typedef struct { MotionVector accelerometer,gyro; } SceMotionSensorState;
#define sceMotionStartSampling() 0
#define sceMotionStopSampling() 0
#define sceMotionGetSensorState(ptr,n) ((ptr)->gyro.x=1.0f,(ptr)->accelerometer.z=-1.0f,0)
#define sceKernelPowerTick(flag) assert((flag)==SCE_KERNEL_POWER_TICK_DEFAULT)
#define sceKernelExitProcess(x) (++exited)
#ifdef TIMING_SIM
static unsigned selected;
static int load_config(u8 *buf) {
    Prefs p=defaults;
    p.item[RATE]=selected;
#ifdef VITA_SIM
    p.item[THEME]=VITA_THEME;
#endif
#ifdef DS_SIM
    p.ds=p.gyro=1;
#endif
    pack_prefs(buf,p);
    return CFG_SIZE;
}
#define sceIoOpen(...) 42
#define sceIoRead(fd,buf,n) ((n)==CFG_SIZE+1 ? load_config(buf) : 0)
#else
#define sceIoOpen(...) IO_NOT_FOUND
#define sceIoRead(...) (-1)
#endif
#define IO_NOT_FOUND (-2)
#define sceIoRemove(...) (-1)
#define sceIoRename(...) (-1)
#define sceIoClose(...) 0
#define sceIoSyncByFd(...) 0
#define sceIoSync(...) 0
#define sceIoWrite(...) (-1)
#define verify_session(x) 0
#ifndef LAUNCHER
#define check_session(x) LOCK_HELD
#endif
#define begin_session(x) 0
#define end_session(x) (++cleanup,0)
static int noop(StartupLog* l,const char *s,...){return 0;}
#define log_before noop
#define log_after noop
#define log_file_result noop
#ifdef ROAM_SIM
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n);
static int sceTouchPeek(int port,SceTouchData *t,int n);
#else
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    frame++;
    assert(frame<1200);
    c->timeStamp=us-(us%8000u);
    if(frame==5||frame==403)c->buttons=SCE_CTRL_CROSS;
    if(frame==330||frame==340||frame==375||frame>=420)c->buttons=9;
    if(frame==345)c->buttons=SCE_CTRL_RIGHT;
    if(frame==350||frame==390)c->buttons=SCE_CTRL_START;
    if(frame==380)c->buttons=SCE_CTRL_TRIANGLE;
    return 1;
}
static int sceTouchPeek(int port,SceTouchData *t,int n){
    if(port==0&&frame>8&&frame<321){
        t->reportNum=1;t->report[0].x=960;t->report[0].y=544;
    }
    if(port==0&&(frame==345||frame==358)){
        t->reportNum=1;t->report[0].x=100;t->report[0].y=90;
    }
    return 1;
}

#endif
