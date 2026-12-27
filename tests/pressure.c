// SPDX-License-Identifier: GPL-3.0-or-later
#define main original_bridge
#include "bridge.c"
#undef main
static int attempts,error,face,fail_at;
static int transmit(void *conn,int cid,const char *fmt,const void *data,int n){
    ++attempts;
    if(error && attempts>=fail_at)return error;
    if(cid==0x45){assert(n==79);face=((const u8*)data)[8];}
    return 0;
}
static void reject(u32 now){
    u8 id=pad.ch[1].requested;
    assert(id);
    feed((u8[]){3,id,8,0,0,0,0x79,0,4,0,0,0},12);
    assert(pad.ch[1].refused==4);
    tick(now,0);
}
int main(void){
    lookup=resolve;bt_lock=enter;bt_unlock=leave;write_l2=sendmock;
    from_app=1;
    assert(!dispatch(OPEN,0,0));
    active=RUNNING;scanning=1;connect_pad();
    pad.ds=true;pad.proto.extended=1;write_l2=transmit;
    Ds4State before=pad.proto;
    error=(int)0x802f0b04u;
    u32 t=0xfffff000u;
    tick(t,0);
    assert(active==RUNNING && attempts==1 && !final_flags && !memcmp(&before,&pad.proto,sizeof before));
    assert(dispatch(POLL,poll_word(buttons(0,0),generation),CENTER)>=0);
    tick(t+11999,0);assert(attempts==1);
    tick(t+12000,0);assert(attempts==2 && flow.delay==24000);
    error=0;tick(t+36000,0);
    assert(attempts==3 && face==8 && dispatch(TX_RECOVERED,0,0)==1 && !pad.last);
    tick(t+50000,0);assert(attempts==3);
    tick(t+52000,0);assert(attempts==4);
    fail_at=6;error=(int)0x802f0b03u;
    for(int j=1;j<=3;j++)assert(enqueue(NULL,1,(u8[]){j},1)>=0);
    tick(t+53000,0);assert(pending==2 && out[0].bytes[0]==2 && out[1].bytes[0]==3);
    error=0;tick(t+65000,0);assert(!pending && tx_recovered==2);
    pad.ch[1]=pad.ch[2]=(Channel){0};pad.armed=false;
    dial=(Dial){.once=true,.fresh=true};previous.waiting=true;
    tick(100000,0);u8 id=pad.ch[1].requested;
    reject(101000);tick(850999,0);assert(!pad.ch[1].requested);
    tick(851000,0);assert(pad.ch[1].requested!=id);
    reject(852000);tick(2851999,0);assert(!pad.ch[1].requested);
    tick(2852000,0);reject(2853000);
    assert(dial.phase==D_FAILED && dial.code==4 && dispatch(CHANNEL_RETRIES,0,0)==2);
    connect_channel(1);connect_channel(2);tick(2900000,0);
    pad.armed=true;error=(int)0x802f0b02u;
    for(u32 now=3000000;now<5200000 && active==RUNNING;now+=2000)tick(now,0);
    assert(active==STOPPING && final_flags==TX_LOST && tx_busy_count<40);
    puts("OK DS4 overflow, timer wrap, released key, reply suffix, bounded channel retries and persistent blockage");
}
