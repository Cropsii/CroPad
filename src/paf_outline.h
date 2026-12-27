// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ui.h"

// The PAF controls live above this transparent illustration. Coverage is stored
// in the surface alpha, so the shell has no baked-in panel or background.
#define SHELL_EDGE RGB(0xc2ccda)
#define SHELL_DETAIL RGB(0x8796a9)
#define SHELL_ACTIVE RGB(0x70ccff)

static inline void outline_pixel(int x,int y,int alpha,u32 color) {
    if(alpha>0 && alpha>(int)(screen[y][x]>>24))
        screen[y][x]=(color&0xffffffu) | ((u32)(alpha>255 ? 255 : alpha)<<24);
}

// Rounded outline. The two edges use a one-pixel coverage ramp in squared
// distance. Only the short curved ends and the border need to be visited.
static void outline_shape(int x,int y,int w,int h,int radius,int pen,u32 color) {
    for(int j=0;j<h;j++) {
        int dy=radius-(j<h/2 ? j : h-1-j);
        if(dy<0)dy=0;
        for(int i=0;i<w;i++) {
            if(i==radius+1 && j>pen && j<h-1-pen && w>2*radius+2)i=w-1-radius;
            int dx=radius-(i<w/2 ? i : w-1-i);
            if(dx<0)dx=0;
            int d=dx*dx+dy*dy;
            int outer=128+(radius*radius-d)*128/radius;
            int inner=radius-pen;
            if(inner>0) {
                int a=128+(d-inner*inner)*128/inner;
                if(a<outer)outer=a;
            }
            outline_pixel(x+i,y+j,outer,color);
        }
    }
}

static void outline_circle(int x,int y,int r,int pen,u32 color) {
    outline_shape(x-r,y-r,2*r+1,2*r+1,r,pen,color);
}

// Short, round-ended strokes for the pad and face symbols.
static void outline_line(int x,int y,int dx,int dy,u32 color) {
    int length=dx*dx+dy*dy;
    for(int j=(dy<0 ? dy : 0)-1;j<=(dy>0 ? dy : 0)+1;j++) {
        for(int i=(dx<0 ? dx : 0)-1;i<=(dx>0 ? dx : 0)+1;i++) {
            int t=i*dx+j*dy;
            if(t<0)t=0;
            if(t>length)t=length;
            int a=i*length-t*dx,b=j*length-t*dy;
            int distance=a*a+b*b;
            if(distance<2*length*length)
                outline_pixel(x+i,y+j,288-distance*212/(length*length),color);
        }
    }
}

static void outline_face(int i,int x,int y,int r,u32 color) {
    switch(i) {
    case 0:
        outline_line(x,y-r,-r,2*r-1,color);
        outline_line(x,y-r,r,2*r-1,color);
        outline_line(x-r,y+r-1,2*r,0,color);
        break;
    case 1: outline_circle(x,y,r,r>5 ? 2 : 1,color);break;
    case 2:
        outline_line(x-r,y-r,2*r,2*r,color);
        outline_line(x-r,y+r,2*r,-2*r,color);
        break;
    case 3: outline_shape(x-r,y-r,2*r+1,2*r+1,2,2,color);break;
    }
}

// Match the colors and order of the controller test on the play screen.
static void face_keys(u32 buttons) {
    rect(0,0,112,32,0);
    for(int i=0;i<4;i++) {
        bool on=buttons&face_bits[i];
        outline_face(i,14+28*i,16,(i<2 ? 9 : 8)+(on ? 2 : 0),on ? INK : face_colors[i]);
    }
}

static void vita_outline(const UI *u) {
    rect(0,0,448,192,0);
    outline_shape(2,3,444,186,81,2,SHELL_EDGE);
    outline_shape(89,15,270,162,5,1,SHELL_DETAIL);
    outline_circle(370,22,4,1,SHELL_DETAIL);
    outline_circle(370,22,1,1,SHELL_EDGE);
    outline_circle(66,159,8,2,SHELL_DETAIL);
    const int hat=(u->b>>16)&15;
    static const int vx[]={0,1,0,-1},vy[]={-1,0,1,0};
    for(int i=0;i<4;i++) {
        int a=vx[i],b=vy[i];
        bool down=hat<8 && ((hat+9-2*i)%8)<3;
        u32 color=down ? SHELL_ACTIVE : SHELL_EDGE;
        int x=46+a*26,y=65+b*26;
        outline_line(x-8*b,y+8*a,16*b,-16*a,color);
        for(int side=-1;side<=1;side+=2) {
            outline_line(x+side*8*b,y-side*8*a,-18*a,-18*b,color);
            outline_line(x-6*a,y-6*b,side*4*b-4*a,-side*4*a-4*b,color);
        }
        x=401+a*22;y=65+b*22;
        bool on=(u->b&face_bits[i])!=0;
        color=on ? SHELL_ACTIVE : SHELL_EDGE;
        outline_circle(x,y,10,on ? 3 : 1,color);
        outline_face(i,x,y,i<2 ? 5 : 4,on ? INK : face_colors[i]);
    }
    for(int side=0;side<2;side++) {
        int x=side ? 391 : 56;
        int dx=(int)(u8)(u->a>>(16*side))-128;
        int dy=(int)(u8)(u->a>>(16*side+8))-128;
        outline_circle(x,123,21,1,SHELL_DETAIL);
        // Round both signed axes symmetrically and keep the cap inside its rim.
        int ox=(dx*6+(dx<0 ? -64 : 64))/128;
        int oy=(dy*6+(dy<0 ? -64 : 64))/128;
        outline_circle(x+ox,123+oy,12,2,dx||dy ? SHELL_ACTIVE : SHELL_EDGE);
        for(int j=0;j<3;j++)
            for(int i=0;i<2;i++)
                outline_circle((side ? 420 : 21)+5*i,108+5*j,1,1,SHELL_DETAIL);
        bool on=(u->b&(256<<side))!=0;
        outline_shape(369+21*side,155,16,8,3,on ? 3 : 1,on ? SHELL_ACTIVE : SHELL_DETAIL);
    }
}
#undef SHELL_EDGE
#undef SHELL_DETAIL
#undef SHELL_ACTIVE
