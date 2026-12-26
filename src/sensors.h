// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Values correspond to the calibration exposed in DS4 feature report 05.
// Axis convention adapted from PS-Vita-DS4BT/app/main.c (MIT).
typedef struct { bool active,failed; u32 sampled; Extras last; } Sensors;
static int16_t scale_motion(float v,float scale){
    float raw=v*scale;
    if(raw!=raw)return 0;
    if(raw>32767)return 32767;
    if(raw< -32768)return -32768;
    return (int16_t)raw;
}
static void sensors_step(Sensors *s,bool enable,u32 t){
    if(!enable){
        if(s->active)sceMotionStopSampling();
        *s=(Sensors){0};
        return;
    }
    if(s->failed)return;
    if(!s->active){
        if(sceMotionStartSampling()<0){s->failed=true;return;}
        s->active=true;
        s->last=rest_extras();
        s->sampled=t-4000u;
    }
    if(t-s->sampled<4000u)return;
    s->sampled=t;
    SceMotionSensorState m={0};
    if(sceMotionGetSensorState(&m,1)<0){
        s->last=rest_extras();
        return;
    }
    const float g=916.73247f;
    s->last.motion[0]=motion_pair(scale_motion(m.gyro.x,g),scale_motion(-m.gyro.z,g));
    s->last.motion[1]=motion_pair(scale_motion(-m.gyro.y,g),scale_motion(m.accelerometer.x,8192));
    s->last.motion[2]=motion_pair(scale_motion(-m.accelerometer.z,8192),scale_motion(-m.accelerometer.y,8192));
}
static void send_extra(UI *u, Sensors *s, u32 epoch, bool charging){
    unsigned tag=epoch<<8;
    unsigned battery=u->battery<0?0:u->battery>100?10:(u->battery+9)/10;
    int rc=cro141Call(DS_FINGERS|tag,u->finger[0]|(charging?CHARGING:0),
                      u->finger[1]|(battery<<28));
    if(rc==0 && s->active && cro141Call(DS_MOTION_A|tag,s->last.motion[0],s->last.motion[1])==0)
        cro141Call(DS_MOTION_B|tag,s->last.motion[2],0);
}
