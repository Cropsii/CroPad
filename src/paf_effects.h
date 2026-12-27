// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "paf_view.h"

enum { RIM_W=240, RIM_H=136, GLINT_W=96, GLINT_H=16 };
typedef struct {
    u32 shine,light,tick;
    bool rim,lit;
    float rgb[3];
} Effects;

static bool has_glints(int page) {
    return page==PAGE_SETTINGS || page==PAGE_EDITOR || page==PAGE_COLORS || page==PAGE_ICONS;
}

static bool menu_motion(const UI *u,int page) {
    unsigned choice=u->coloring ? u->draft_color : u->prefs.wave;
    return u->prefs.ds && u->prefs.gyro && !u->labels.native &&
           !(choice&WAVE_STILL) && has_glints(page);
}

// A narrow white reflection with a broad, faint shoulder. The transparent
// ends keep the glint inside the button bevel at every tilt angle.
static void paint_glint(u32 position) {
    int px=position&255,py=(position>>8)&255;
    for(int x=0;x<GLINT_W;x++){
        float dx=(float)x-px,d=dx*dx;
        float edge=(x<48 ? x : 95-x)/9.0f;
        if(edge>1)edge=1;
        float peak=135/(1+d*0.014f);
        float halo=40/(1+d*0.0025f);
        float row=py*0.72f+0.0015f*d;
        for(int y=0;y<GLINT_H;y++){
            float dy=y-row;
            float a=edge*(peak/(1+dy*dy*0.8f)+halo/(1+dy*dy*0.095f));
            screen[y][x]=((u32)a<<24)|0x00ffffffu;
        }
    }
}
static void glint_frame(Effects *e,u32 position) {
    if(position==e->shine)return;
    if(position){
        paint_glint(position);
        if(!native_image(W_glint_palette,GLINT_W,GLINT_H,screen[0]))position=0;
    }
    if(!position || !e->shine)native_glints(position!=0);
    e->shine=position;
}

// Upload one neutral mask. Only the PAF tint changes during gameplay.
static void paint_rim(void) {
    for(int y=0;y<RIM_H;y++){
        float dy=y<RIM_H/2 ? y : RIM_H-1-y;
        for(int x=0;x<RIM_W;x++){
            float dx=x<RIM_W/2 ? x : RIM_W-1-x;
            float side=1-dx/23,cap=1-dy/16;
            if(side<0)side=0;
            if(cap<0)cap=0;
            float a=side*side*(0.95f-0.005f*dy);
            float b=cap*cap*(0.85f-0.003f*dx);
            screen[y][x]=((u32)(195*(a+b-a*b))<<24)|0x00ffffffu;
        }
    }
}
static void rim_frame(Effects *e,u32 light,u32 t) {
    if(!light){
        if(e->lit)native_visible(W_rim,0);
        e->lit=false;
        e->light=0;
        return;
    }
    if(!e->rim){
        paint_rim();
        if(!native_image(W_rim,RIM_W,RIM_H,screen[0]))return;
        e->rim=true;
    }
    if(e->light==light){e->tick=t;return;}
    u32 dt=t-e->tick;
    if(e->lit && dt<16000u)return;
    float mix=!e->lit || dt>=100000u ? 1 : dt/(dt+40000.0f);
    bool done=true;
    for(int i=0;i<3;i++){
        float target=((light>>(16-i*8))&255)/255.0f;
        float delta=target-e->rgb[i];
        if(fabsf(delta)<0.004f || mix==1)e->rgb[i]=target;
        else {e->rgb[i]+=delta*mix;done=false;}
    }
    e->tick=t;
    e->light=done ? light : 0;
    native_light(e->rgb[0],e->rgb[1],e->rgb[2]);
    if(!e->lit)native_visible(W_rim,1);
    e->lit=true;
}
static u32 ds4_light(const UI *ui,int page) {
    return page==PAGE_PLAY && ui->prefs.ds && !(ui->st&PAUSED) ?
           ui->feedback&0xffffffu : 0;
}
