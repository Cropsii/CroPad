// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ds4/ds4.h"
#include <stdbool.h>
// Register-only extension. No user pointer crosses into the worker.
// Bits 0..10 X, 11..20 Y, 21..27 tracking ID (0 means inactive).
typedef struct { uint32_t f[2], motion[3]; } Extras;
enum { DS_FINGERS=32, DS_MOTION_A, DS_MOTION_B, DS_STATUS };
#define TOUCH_BITS 0x0fffffffu
#define SOFT_PS (1u<<28)
#define SOFT_CLICK (1u<<29)
#define CHARGING (1u<<30)
static inline uint32_t pack_touch(unsigned x,unsigned y,unsigned id){
    return (x & 2047u) | ((y & 1023u)<<11) | (((id%127u)+1u)<<21);
}
static inline uint32_t touch_at(int x,int y,unsigned id){
    if(x<652 || x>=1268 || y<390 || y>=686)return 0;
    return pack_touch((x-652)*1919/615,(y-390)*941/295,id);
}
static inline uint32_t soft_at(int x,int y){
    if(y<850 || y>=934)return 0;
    if(x>=656 && x<928)return SOFT_PS;
    if(x>=992 && x<1264)return SOFT_CLICK;
    return 0;
}
static inline bool ds_screen_key(int x,int y){
    return x>=672&&x<1248&&y>=954&&y<1060;
}
static inline Ds4Touch unpack_touch(uint32_t f){
    unsigned x=f&2047u,y=(f>>11)&1023u,id=(f>>21)&127u;
    return (Ds4Touch){id!=0,id,x>1919?1919:x,y>941?941:y};
}
static inline uint32_t motion_pair(int16_t lo,int16_t hi){
    return (uint16_t)lo|((uint32_t)(uint16_t)hi<<16);
}
static inline Extras rest_extras(void){
    Extras x={0};x.motion[2]=8192;return x;
}
