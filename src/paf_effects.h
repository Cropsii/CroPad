// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "paf_view.h"

enum { GLINT_W=96, GLINT_H=16 };
typedef struct {
    u32 shine;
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
