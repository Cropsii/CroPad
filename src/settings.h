// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rate.h"
#include <string.h>
enum { REAR, FRONT, BOTH, NONE, NINPUT };
enum { DEAD=4, TIMER, LAYOUT, RATE, THEME, LANGUAGE, NROWS };
enum { ENGLISH, RUSSIAN };
// CPD5 used 0 for the unverified native renderer. Only a confirmed selection
// from CPD6 or later may start it again without staging a Classic fallback.
enum { VITA_THEME, CLASSIC_THEME, VITA_PREVIEW };
enum { WAVE_COLORS=12, WAVE_BLUE=7, WAVE_STILL=0x80 };
typedef struct { u8 item[NROWS]; u8 ds,gyro,wave; } Prefs;
static const Prefs defaults={{REAR,REAR,REAR,REAR,2,0,0,0,CLASSIC_THEME,ENGLISH},0,0,WAVE_BLUE};
// LAYOUT occupies the old screen power row. Keep its CPD1-4 byte for compatibility.
// The active mapping itself lives in the game bank.
static const u8 choices[NROWS]={4,4,4,4,5,4,2,3,2,2};
static const u8 deadzones[]={0,6,12,18,24};
static const u8 seconds[]={0,15,30,60};
static const u32 masks[]={64,128,1024,2048};
static inline void advance(Prefs *p,int row,int change){
    if(row<0||row>=NROWS||row==LAYOUT)return;
    if(row==THEME){
        if(change)p->item[THEME]=p->item[THEME]==CLASSIC_THEME ? VITA_PREVIEW : CLASSIC_THEME;
        return;
    }
    int n=choices[row];
    p->item[row]=(p->item[row]+n+change)%n;
}
static inline u32 touches(Prefs p,u32 rear,u32 front){
    u32 result=0;
    for(int i=0;i<4;i++){
        int mode=p.item[i];
        if(mode==REAR||mode==BOTH)result|=rear&masks[i];
        if(mode==FRONT||mode==BOTH)result|=front&masks[i];
    }
    return result;
}
static inline u8 adjust(int raw,int d){
    int v=raw-128, m=v<0?-v:v, lim=v<0?128:127;
    if(m<=d)return 128;
    int out=((m-d)*lim+(lim-d)/2)/(lim-d);
    return v<0?128-out:128+out;
}
static inline u32 sticks_for(Prefs p,int a,int b,int c,int e){
    int d=deadzones[p.item[DEAD]];
    return STICKS(adjust(a,d),adjust(b,d),adjust(c,d),adjust(e,d));
}
enum { CFG_SIZE = 4 + NROWS + 4 };
static inline u8 cfg_check(const u8 *buf,int length) {
    u8 sum=0;
    for(int i=0;i<length;i++) sum=(u8)(sum*31u+buf[i]);
    return sum;
}
static inline void pack_prefs(u8 *out,Prefs p){
    memcpy(out,"CPD7",4);
    memcpy(out+4,p.item,NROWS);
    out[4+NROWS]=p.ds;out[5+NROWS]=p.gyro;
    out[6+NROWS]=p.wave;
    out[CFG_SIZE-1]=cfg_check(out,CFG_SIZE-1);
}
static inline bool unpack_prefs(Prefs *out,const u8 *data,int n){
    // Older versions had a Russian-only UI. CPD3 added the two profile bytes.
    bool old_theme=false;
    int rows;
    const char *magic;
    switch(n){
    case 12: rows=7; magic="CPD1"; break;
    case 13: rows=8; magic="CPD2"; break;
    case 15: rows=8; magic="CPD3"; break;
    case 16: rows=9; magic="CPD4"; break;
    case 17:
        old_theme=!memcmp(data,"CPD5",4);
        rows=10; magic=old_theme ? "CPD5" : "CPD6"; break;
    case CFG_SIZE: rows=NROWS; magic="CPD7"; break;
    default: return false;
    }
    if(memcmp(data,magic,4)||data[n-1]!=cfg_check(data,n-1))return false;
    Prefs p=defaults;
    p.item[LANGUAGE]=RUSSIAN;
    if(n>=15){
        p.ds=data[4+rows];p.gyro=data[5+rows];
        if(p.ds>1 || p.gyro>1)return false;
    }
    if(n==CFG_SIZE){
        p.wave=data[6+rows];
        if((p.wave & ~WAVE_STILL)>=WAVE_COLORS)return false;
    }
    for(int i=0;i<rows;i++){
        // CPD5 inserts Theme just before Language.
        int row=n==16 && i==8 ? LANGUAGE : i;
        if(row==THEME && !old_theme && data[4+i]==VITA_PREVIEW) {
            p.item[THEME]=VITA_PREVIEW;
            continue;
        }
        if(data[4+i]>=choices[row])return false;
        if(row==THEME && old_theme)continue;
        p.item[row]=data[4+i];
    }
    *out=p;
    return true;
}
typedef struct {bool down,done;u32 since;} Hold;
static inline bool held_for(Hold *h,bool pressed,u32 t,u32 duration){
    if(!pressed){*h=(Hold){0};return false;}
    if(!h->down){h->down=true;h->since=t;}
    if(h->done || t-h->since<duration)return false;
    h->done=true;
    return true;
}
typedef struct {bool dark;u32 since;Hold center;} DisplayMode;
static inline bool center_hit(int x,int y){
    return x>=720&&x<1200&&y>=426&&y<662;
}
static inline bool display_step(DisplayMode *d,Prefs p,bool playing,bool center,bool wake,u32 t){
    bool toggle=held_for(&d->center,center,t,550000u);
    u32 delay=seconds[p.item[TIMER]]*1000000u;
    bool old=d->dark;
    if(!playing||wake)d->dark=false;
    else if(toggle)d->dark=!d->dark;
    else if(!d->dark&&delay&&t-d->since>=delay&&!center)d->dark=true;
    if(!playing||wake||old!=d->dark)d->since=t;
    return old!=d->dark;
}

// START and SELECT are passed to games individually. Give the second key
// 48 ms to complete the local shortcut. Preserve even a short single tap.
typedef struct { u32 bit, since, pulse, at; bool sent; } Shortcut;
static inline u32 game_keys(Shortcut *s,u32 raw,bool blocked,u32 t){
    const u32 pair=1u|8u;
    u32 held=raw&pair;
    if(blocked||held==pair){*s=(Shortcut){0};return 0;}
    if(s->pulse && t-s->at>=20000u)s->pulse=0;
    if(held!=s->bit){
        if(s->bit&&!s->sent){s->pulse=s->bit;s->at=t;}
        s->bit=held;s->since=t;s->sent=false;
    }
    if(held&&t-s->since>=48000u)s->sent=true;
    return (raw&~pair)|(s->sent?held:s->pulse);
}
// Never replay a deflected stick after confirmation, wake, pause or a menu.
// Re-enable each stick independently as soon as it reaches the centre.
static inline u32 release_sticks(u32 axes,u32 *blocked){
    for(int i=0;i<2;++i){
        u32 mask=0xffffu<<(16*i);
        if(!(*blocked&mask))continue;
        int x=(axes>>(16*i))&255, y=(axes>>(16*i+8))&255;
        if(x>=116&&x<=140&&y>=116&&y<=140)*blocked&=~mask;
        axes=(axes&~mask)|(CENTER&mask);
    }
    return axes;
}
