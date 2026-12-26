// SPDX-License-Identifier: GPL-3.0-or-later
#define HOST_TEST 1
#include "../src/driver.c"
#include <stdio.h>
static int refusals;
static void *resolve(void *s, int type, u32 a, u32 b) {
    return available && a == 123 && b == 0x45 ? &address : NULL;
}
static int enter(void) { return 0; }
static void leave(void) {}
static int tx_count, writes;
static Packet snapshot;
static int sendmock(void *c, int cid, const char *fmt, const void *data, int n) {
    assert(c == &address && !strcmp(fmt, "#"));
    ++writes;
    if (cid==1 && n==12 && ((const u8*)data)[1]==55) {
        assert(!memcmp(data,(u8[]){3,55,8,0,0,0,0x68,0,2,0,0,0},12));
        ++refusals;
    }
    if (cid == 0x45) {
        assert(n == 9);
        memcpy(snapshot.v, data, n);
        tx_count++;
    }
    return 0;
}
static void feed(u8 *q, int n) {
    u8 f[128] = {0, 0, n + 4, 0, n, 0, 1, 0};
    memcpy(f + 8, q, n);
    assert(rx(&address, f, n + 8) == 0);
}
static void connect_channel(int i) {
    feed((u8[]){2, 10, 4, 0, i == 0 ? 1 : i == 1 ? 17 : 19, 0, 0x43 + i, 0}, 8);
    feed((u8[]){4, 18, 4, 0, 0x78 + i, 0, 0, 0}, 8);
    feed((u8[]){5, pad.ch[i].id, 6, 0, 0x78 + i, 0, 0, 0, 0, 0}, 10);
}
static void connect_pad(void) {
    forget();
    int before=writes;
    connect_channel(1);
    connect_channel(2);
    assert(pending==6 && writes==before);
    next_ev = (SceBtEvent){5, 123, 0x45};
    events();
    tick(10000, 0);
    assert(linked && !tx_count && pending==0 && writes==before+6);
    assert(!dispatch(ARM, generation, 0));
    tick(11000,0);
    assert(tx_count==1&&!memcmp(snapshot.v,neutral().v,9));
    tx_count=0;
    assert(dispatch(POLL,poll_word(buttons(0x4000,0),generation),CENTER)>=0);
    tick(12000, 0);
    assert(tx_count == 1 && snapshot.v[2] == 1);
}
int main(void) {
    lookup = resolve;
    bt_lock = enter;
    bt_unlock = leave;
    write_l2 = sendmock;
    from_app = 0;
    assert(dispatch(OPEN, 0, 0) < 0);
    from_app = 1;
    assert(dispatch(IDLE,0,0)==1);
    assert(dispatch(ABI, 0, 0) == DRIVER_ABI);
    assert(!dispatch(OPEN, 0, 0));
    assert(dispatch(INIT_RUN, BT_HOOK, 0) == -101);
    assert(!init_request);
    assert(!dispatch(INIT_RUN, BT_CONFIG, 0));
    assert(init_request == BT_CONFIG && dispatch(INIT_RESULT, 0, 0) == INIT_BUSY);
    assert(dispatch(INIT_RUN, BT_CONFIG, 0) == -101);
    init_request = 0;
    init_result = 0;
    assert(!dispatch(IDLE,0,0));
    assert(dispatch(POLL,0,CENTER)==STARTING);
    assert(dispatch(OPEN,0,0)==-101);
    active = RUNNING;
    scanning = 1;
    assert(take());
    for(int i=0;i<1000;i++) assert(dispatch(POLL,0,CENTER)==POLL_BUSY);
    assert(dispatch(ARM,generation,0)==POLL_BUSY && !enable);
    drop();
    assert((dispatch(POLL,0,CENTER)&FLAG_MASK)==DISC);
    puts("OK 1000 contended polls, blocked ARM, resumed polling");
    assert(dispatch(ARM, generation, 0) < 0);
    assert(rx(&address, (u8[]){0, 0, 4, 0, 0, 0, 0x30, 0}, 8) == 1);
    connect_pad();
    tick(13000, 0);
    assert(tx_count == 1);
    assert(!timed_out(255000));
    assert(timed_out(255001));
    tick(255001, 1);
    assert(tx_count == 2 && !memcmp(snapshot.v, neutral().v, 9) && !pad.armed);
    tx_count = 0;
    connect_pad();
    available = 0;
    tick(30000, 0);
    assert(!linked && !pad.armed && tx_count == 1);
    available = 1;
    tx_count = 0;
    connect_pad();
    next_ev = (SceBtEvent){6, 123, 0x45};
    events();
    assert(!linked && !pad.armed);
    int baseline = writes;
    connect_channel(1);
    connect_channel(2);
    tick(33000, 0);
    assert(!linked && writes == baseline && pending == 6);
    next_ev = (SceBtEvent){5, 123, 0x45};
    events();
    tick(35000, 0);
    assert(linked && writes == baseline + 6 && !pad.armed);
    forget();
    puts("OK after disconnect: no reuse before fresh link event, no auto-arm");
    clear_previous();
    assert(begin_window(clock_us)==1);
    baseline=writes;
    available=0;
    connect_channel(0);
    tick(50000,0);
    assert(!linked && writes==baseline && (route&NOT_FOUND) && first_psm==1);
    tick(clock_us+5000001,0);
    assert(!pending && !peer_tag && (route&EXPIRED_REQUEST));
    available=1;
    connect_channel(0);
    tick(52000,0);
    assert(linked && writes==baseline+3 && (route&MATCHED) && (route&SENT) && !pad.armed);
    forget();
    assert(begin_window(clock_us+180000001)==0);
    puts("OK renewed search, no stale TX, orphan request expiry, verified SDP link and candidate expiry");
    int rx_context=0;
    baseline=writes;
    next_ev=(SceBtEvent){5,123,0x45}; events();
    u8 open[]={0x42,0x20,12,0,8,0,1,0,2,10,4,0,1,0,0x43,0};
    assert(rx(&rx_context,open,sizeof open)==0);
    tick(55000,0);
    assert(!linked && writes==baseline+1 && pending==2 && (route&ECHO_SENT));
    u8 reply[20]={0x43,0x20,16,0,12,0,1,0};
    memcpy(reply+8,echo.request,12); reply[8]=9;
    int old_fallback=fallback;
    assert(rx(&rx_context,reply,sizeof reply)==old_fallback+1);
    reply[0]=0x42; reply[19]^=1;
    assert(rx(&rx_context,reply,sizeof reply)==old_fallback+2);
    tick(56000,0);
    assert(!linked && writes==baseline+1 && !echo.confirmed);
    reply[19]^=1;
    assert(rx(&rx_context,reply,sizeof reply)==0);
    tick(57000,0);
    assert(linked && tx_tag==(uintptr_t)&address && writes==baseline+3 && !pad.armed);
    assert(dispatch(ARM,generation,0)<0);
    u8 config[]={0x42,0x20,12,0,8,0,1,0,4,18,4,0,0x78,0,0,0};
    u8 ack[]={0x42,0x20,14,0,10,0,1,0,5,pad.ch[0].id,6,0,0x78,0,0,0,0,0};
    assert(!rx(&rx_context,config,sizeof config));
    assert(!rx(&rx_context,ack,sizeof ack));
    tick(57200,0);
    u8 search[]={0x42,0x20,17,0,13,0,0x78,0,2,0,13,0,8,53,3,25,17,36,0,10,0};
    assert(!rx(&rx_context,search,sizeof search));
    tick(57400,0);
    assert(pad.queried && pad.queries==1 && writes==baseline+5 && !pad.armed);
    puts("OK echo followed by SDP channel configuration and HID service query");
    available=0; tick(58000,0);
    assert(!linked && !echo.target && !pending);
    available=1;
    puts("OK distinct RX/TX, unrelated ACL and wrong echo rejected, matched reply, no auto-arm, stale TX dropped");
    begin_window(clock_us);
    baseline=writes;
    assert(!rx(&rx_context,open,sizeof open));
    tick(59000,0);
    u8 empty[]={0x43,0x20,8,0,4,0,1,0,9,echo.request[1],0,0};
    assert(rx(&rx_context,empty,sizeof empty)!=0 && (route&WRONG_LINK));
    empty[0]=0x42; empty[10]=1;
    assert(rx(&rx_context,empty,sizeof empty)!=0 && !echo.retry);
    empty[10]=0;
    assert(!rx(&rx_context,empty,sizeof empty) && echo.retry);
    assert(rx(&rx_context,empty,sizeof empty)!=0);
    tick(60000,0);
    assert(!linked && writes==baseline+2 && (route&SECOND_SENT));
    assert(empty[9]!=echo.request[1] && rx(&rx_context,empty,sizeof empty)!=0);
    empty[9]=echo.request[1];
    assert(!rx(&rx_context,empty,sizeof empty));
    tick(61000,0);
    assert(linked && (route&EMPTY_OK) && writes==baseline+4 && !pad.armed);
    ack[9]=pad.ch[0].id;
    assert(!rx(&rx_context,config,sizeof config));
    assert(!rx(&rx_context,ack,sizeof ack));
    tick(62000,0);
    assert(!rx(&rx_context,search,sizeof search));
    tick(63000,0);
    assert((route&SDP_IN)&&(route&SDP_OUT)&&(route&SDP_DATA)&&!(route&SDP_ERROR));
    assert(pad.queried && writes==baseline+6 && !pad.armed);
    int prev=tx_count;
    for(int i=1;i<=2;++i){
        open[9]++; open[12]=i==1?17:19; open[14]=0x43+i;
        config[12]=ack[12]=0x78+i;
        assert(!rx(&rx_context,open,sizeof open));
        tick(64000+i*1000,0);
        ack[9]=pad.ch[i].id;
        assert(!rx(&rx_context,config,sizeof config));
        assert(!rx(&rx_context,ack,sizeof ack));
        tick(64500+i*1000,0);
        assert(!pad.armed && tx_count==prev);
    }
    u8 media[]={0x42,0x20,12,0,8,0,1,0,2,55,4,0,0x19,0,0x68,0};
    assert(rx(&rx_context,media,sizeof media)>0 && !media_reply[1]);
    assert(!dispatch(ARM,generation,0));
    tick(66800,0);
    assert(tx_count==prev+1&&!memcmp(snapshot.v,neutral().v,9));
    ++prev;
    assert(dispatch(POLL,poll_word(buttons(0x4000,0),generation),CENTER)>=0);
    tick(67000,0);
    assert(tx_count==prev+1 && snapshot.v[2]==1 && pad.armed);
    puts("OK both HID channels, explicit consent and Cross report after two empty responses");
    puts("OK Windows empty Echo twice, stale ID and wrong ACL rejected, SDP HID search");
    media[0]++;
    assert(rx(&rx_context,media,sizeof media)>0);
    media[0]--;
    assert(rx(&address,media,sizeof media)>0);
    media[12]=0x17;
    assert(rx(&rx_context,media,sizeof media)>0);
    media[12]=0x19;
    assert(!rx(&rx_context,media,sizeof media) && !refusals && !pending);
    tick(68000,0);
    assert(refusals==1 && media_refusals==1 && pad.armed && !disconnect_calls);
    assert(!dispatch(END, END_PC, 0));
    disconnect_rc=-42;
    tick(69000,1);
    assert(disconnect_calls==1 && dispatch(PC_DISCONNECT,0,0)==-42);
    assert(!memcmp(snapshot.v,neutral().v,9) && !pad.armed && !session_error);
    puts("OK active PC media only, async refusal, neutral, nonfatal system disconnect failure");
    assert(dispatch(POLL, 0, 0) == EXPIRED);
    active=RUNNING;
    tx_count=0;connect_pad();
    assert(!dispatch(END,END_PC,0));
    available=0;tick(70000,1);available=1;
    assert(!linked && disconnect_calls==1);
    active=RUNNING;
    for(int i=0;i<OUT_LIMIT;i++) assert(!enqueue(0,1,(u8[]){1},1));
    assert(enqueue(0,1,(u8[]){2},1)==-112 && active==STOPPING);
    assert(dispatch(POLL,0,0)==-112);
    forget();
    assert(pending==0);
    puts("OK queued replies, overflow handling, shutdown, no direct TX on receive");
    puts("OK simulated driver: app identity, events, consent, timeout release, stale connection, "
         "disconnect");
    return 0;
}
