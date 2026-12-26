// SPDX-License-Identifier: GPL-3.0-or-later
// Run production snapshot and render_loop code with pthreads. Deliberately
// stall the first draw while the producer overwrites the pending frame.
#include <pthread.h>
#include <stdatomic.h>
#include <sched.h>
#include <assert.h>
#include <stdio.h>
#include "settings.h"
typedef struct {Prefs prefs;u32 a,b;} UI;
typedef int SceUID;
typedef unsigned SceSize;
static pthread_t worker;
static int (*entry)(SceSize,void *);
static atomic_int blocked_draw,displayed,off,on;
static int fail;
static void *job(void *unused) { (void)unused; entry(0,NULL); return NULL; }
static int sceKernelCreateThread(const char *n,int (*f)(SceSize,void *),int p,int s,int a,int b,void *v){
    (void)n;(void)p;(void)s;(void)a;(void)b;(void)v;
    entry=f; return fail?-1:7;
}
static int sceKernelStartThread(int id,int size,void *d){
    (void)id;(void)size;(void)d;
    assert(!pthread_create(&worker,NULL,job,NULL)); return 0;
}
static int sceKernelWaitThreadEnd(int id,int *v,void *t){
    (void)id;(void)v;(void)t; return pthread_join(worker,NULL);
}
static void sceKernelDeleteThread(int id){assert(id==7);}
static void sceKernelDelayThread(int delay){(void)delay;sched_yield();}
static void set_display(bool dark,bool black){
    assert(!black);if(dark)off++;else on++;
}
static void present(const UI *v){
    assert(v->a==~v->b);
    if(v->a==1){blocked_draw=1;while(blocked_draw==1)sched_yield();}
    displayed=(int)v->a;
}
#include "render.h"
static void send_frame(u32 i,bool dark){
    UI ui={defaults,i,~i};
    while(!publish(&ui,dark))sched_yield();
}
int main(void){
    fail=1;
    assert(start_painter()<0);send_frame(7,false);assert(displayed==7);
    fail=0;
    assert(!start_painter());
    send_frame(1,false);
    while(!blocked_draw)sched_yield();
    for(u32 i=2;i<=100000;i++)send_frame(i,false);
    assert(displayed==7);
    blocked_draw=2;
    while(displayed!=100000)sched_yield();
    send_frame(100001,true);
    while(!off)sched_yield();
    send_frame(100002,false);
    while(displayed!=100002)sched_yield();
    assert(on==1);
    send_frame(100003,true);
    while(off<2)sched_yield();
    assert(stop_painter()&&on==2);
    puts("OK blocked renderer, 100000 snapshots, newest frame wins, wake, exit and fallback");
}
