// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <math.h>
#include "ui.h"
#include "paf_api.h"

// Geometry reference: VitaXMB's notes on the PSP SolidWave renderer.
// https://github.com/dekiller82/VitaXMB/blob/2a002214a9ad6b8358ae90d0f1c8bd4cc909fe82/src/render/swave.h
// CroPad builds its own curves, lighting and colors. No firmware assets.
enum { WAVE_WIDTH=320, WAVE_HEIGHT=180, WAVE_PERIOD=33333 };
static const struct { u32 rgb; const char *en,*ru; } wave_colors[WAVE_COLORS]={
    {0xa1b7ce,"Silver","Серебро"}, {0xeac564,"Yellow","Жёлтый"},
    {0x87ce35,"Lime","Лайм"},      {0xf071a9,"Pink","Розовый"},
    {0x19b378,"Green","Зелёный"},  {0xb092fa,"Lilac","Сиреневый"},
    {0x0cc9e1,"Turquoise","Бирюзовый"}, {0x1b83fa,"Blue","Синий"},
    {0x8752ec,"Violet","Фиолетовый"}, {0xf49b1b,"Gold","Золотой"},
    {0xc88456,"Copper","Медный"},   {0xf04a53,"Red","Красный"}
};

typedef struct {
    u32 tick,buttons;
    float phase[3],drift,pan,tilt,pressure,origin,pulse;
    float rgb[3];
    u8 color;
    bool started;
} Wave;

typedef struct {
    u32 axes,buttons;
    int x,y; // screen coordinates plus one, zero means no contact
    u8 choice;
    bool visible;
} WaveInput;

static WaveInput wave_input(const UI *u,int page) {
    return (WaveInput){u->a,u->b,u->wave_x,u->wave_y,u->coloring ? u->draft_color : u->prefs.wave,
        page==PAGE_SETTINGS || page==PAGE_EDITOR || page==PAGE_ICONS ||
        page==PAGE_COLORS || page==PAGE_LINK};
}

static float wave_axis(int n) {
    int delta=(n&255)-128;
    return delta>12 ? (delta-12)/115.0f : delta< -12 ? (delta+12)/116.0f : 0;
}

// Run only on the PAF thread. A pause discards elapsed time, not the pose.
static bool wave_step(Wave *w,WaveInput in,u32 time) {
    if(!in.visible){w->started=false;return false;}
    u32 elapsed=time-w->tick;
    bool fresh=!w->started;
    bool changed=fresh || w->color!=in.choice;
    if(!changed && (elapsed<WAVE_PERIOD || (in.choice&WAVE_STILL)))return false;
    w->tick=changed ? time : time-elapsed%WAVE_PERIOD;
    w->started=true;
    w->color=in.choice;
    u32 rgb=wave_colors[in.choice&~WAVE_STILL].rgb;
    float dt=fresh ? 0 : (elapsed>99999 ? 3 : elapsed/WAVE_PERIOD)*(WAVE_PERIOD/1000000.0f);
    bool still=(in.choice&WAVE_STILL)!=0;
    for(int k=0;k<3;k++){
        float target=(rgb>>(16-8*k))&255;
        w->rgb[k]+= (target-w->rgb[k])*(fresh || still ? 1 : 8*dt);
    }
    if(fresh || still){w->buttons=in.buttons;return true;}
    const float tau=6.2831853f;
    w->drift+=dt*0.127f;
    if(w->drift>=tau)w->drift-=tau;
    float ease=7*dt;
    float pan=wave_axis(in.axes)+0.4f*wave_axis(in.axes>>16);
    float tilt=wave_axis(in.axes>>8)+0.4f*wave_axis(in.axes>>24);
    w->pan+=ease*(pan-w->pan);
    w->tilt+=ease*(tilt-w->tilt);
    if(in.x)w->origin=(in.x-1)/959.0f;
    w->pressure+=ease*((in.x ? (272-in.y)/272.0f : 0)-w->pressure);
    if((in.buttons & ~w->buttons & 0xfff) ||
       ((in.buttons>>16)<8 && (in.buttons>>16)!=(w->buttons>>16)))w->pulse=1;
    w->buttons=in.buttons;
    float speed=1.05f+0.05f*sinf(w->drift)+0.75f*w->pulse;
    w->pulse*=1-3*dt;
    for(int k=0;k<3;k++){
        static const float velocity[3]={0.55f,-0.36f,0.72f};
        w->phase[k]+=dt*velocity[k]*speed*(1+0.16f*sinf(w->drift+2*k));
        if(w->phase[k]>tau)w->phase[k]-=tau;
        if(w->phase[k]<-tau)w->phase[k]+=tau;
    }
    return true;
}

// Two offset rows of 16 control points. Vary the amplitude and wavelength
// of each harmonic separately so neither sheet translates as a rigid unit.
static void wave_heights(const Wave *w,float points[2][16]) {
    float amp[3]={0.197f+0.035f*sinf(w->drift),0.076f+0.02f*cosf(2*w->drift),0.033f};
    float frequency[3]={6.2f+0.6f*cosf(w->drift),9.2f+0.8f*sinf(w->drift),13.1f};
    for(int layer=0;layer<2;layer++)for(int i=0;i<16;i++){
        float x=i/16.0f+layer*0.05f;
        float offset=6*(x-w->origin);
        float h=0.46f+layer*0.074f-w->tilt*(0.08f+0.025f*layer)
               +0.19f*w->pressure/(1+offset*offset);
        for(int k=0;k<3;k++)
            h+=amp[k]*sinf(w->phase[k]+1.5f+2.3f*k-(x+w->pan*0.08f)*frequency[k]+layer*k*0.49f);
        points[layer][i]=h;
    }
}

static float wave_spline(const float *p,float t) {
    float u=1-t;
    return (p[0]*u*u*u+p[1]*(4-6*t*t+3*t*t*t)+
            p[2]*(4-6*u*u+3*u*u*u)+p[3]*t*t*t)/6;
}

// Sample a curved, nine-point cross-section. The thin specular rim and
// the broad reflected light below it are added for both sheets.
static void wave_profile(u8 light[256]) {
    static const u8 angle[]={0,9,16,25,36,49,64,80,90};
    static const u8 shine[]={105,71,35,17,6,2,7,3,0};
    int a=0;
    for(int i=1;i<9;i++){
        int b=(int)(255*(1-cosf(angle[i]*0.017453293f))+0.5f);
        if(b>255)b=255;
        for(int j=a;j<=b;j++)light[j]=(shine[i-1]*(b-j)+shine[i]*(j-a))/(b-a);
        a=b;
    }
}

// One light lookup per layer and one palette lookup per pixel. The small
// previews use the very same surface math as the full background.
static void wave_paint(const Wave *w,int width,int height) {
    u32 palette[256];
    u8 light[256];
    float points[2][16];
    wave_profile(light);
    wave_heights(w,points);
    for(int i=0;i<256;i++){
        u32 c=0xff000000u;
        for(int k=0;k<3;k++){
            int v=3+3*k+(int)(w->rgb[k]*i/255)+(i>116 ? (i-116)*3/4 : 0);
            c|=(u32)(v>255 ? 255 : v)<<(8*k);
        }
        palette[i]=c;
    }
    for(int x=0;x<width;x++){
        float t=13.0f*x/width;
        int n=(int)t;
        int top[2],step[2];
        for(int j=0;j<2;j++){
            float h=wave_spline(&points[j][n],t-n)*height;
            if(h<2)h=2;
            top[j]=(int)((height-h)*256);
            step[j]=(int)(65536/h);
        }
        // Keep text legible in the left pane while lighting the right edge.
        int gain=100+112*x/width;
        for(int y=0;y<height;y++){
            int energy=0;
            for(int j=0;j<2;j++){
                int d=y*256-top[j];
                if(d>=0){
                    unsigned idx=(unsigned)d*step[j]>>16;
                    if(idx<256)energy+=light[idx];
                }else if(d> -384)energy+=(384+d)*light[0]/384;
            }
            int sky=16+(height-y)*40/height+16*x/width;
            int value=sky+((energy*gain)>>8);
            screen[y][x]=palette[value>255 ? 255 : value];
        }
    }
}

static void wave_frame(Wave *w,WaveInput in,u32 time) {
    if(!wave_step(w,in,time))return;
    wave_paint(w,WAVE_WIDTH,WAVE_HEIGHT);
    native_image(W_wave,WAVE_WIDTH,WAVE_HEIGHT,screen[0]);
}
