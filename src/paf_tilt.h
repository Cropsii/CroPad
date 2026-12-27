// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdatomic.h>

// Only the controls thread owns sampling. Pass a quantized reflection position
// to the renderer independently of UI snapshots and of DS4 motion reports.
typedef struct {
    bool active,failed;
    u32 tick;
    float x,y;
} MenuTilt;
static atomic_uint reflected;

static float tilt_limit(float v) {
    if(v!=v)return 0;
    return v < -1 ? -1 : v > 1 ? 1 : v;
}
static void tilt_step(MenuTilt *s,bool enabled,u32 t) {
    if(!enabled){
        if(s->active)sceMotionStopSampling();
        if(s->active || s->failed){
            *s=(MenuTilt){0};
            atomic_store(&reflected,0);
        }
        return;
    }
    if(s->failed)return;
    if(!s->active){
        if(sceMotionStartSampling()<0){s->failed=true;return;}
        s->active=true;
        s->tick=t-33333u;
    }
    if(t-s->tick<33333u)return;
    s->tick=t;
    SceMotionSensorState m={0};
    if(sceMotionGetSensorState(&m,1)<0){
        atomic_store(&reflected,0);
        return;
    }
    // Gravity holds the reflection steady at rest. Angular velocity leads
    // the highlight into a turn without integrating gyro drift.
    float x=tilt_limit(-1.75f*m.accelerometer.x+0.15f*m.gyro.y);
    float y=tilt_limit(1.65f*(m.accelerometer.y+0.56f)-0.12f*m.gyro.x);
    s->x+=0.24f*(x-s->x);
    s->y+=0.24f*(y-s->y);
    unsigned px=(unsigned)(47.5f+s->x*36.0f);
    unsigned py=(unsigned)(8.5f+s->y*4.0f);
    atomic_store(&reflected,px|(py<<8));
}
