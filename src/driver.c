// SPDX-License-Identifier: GPL-3.0-or-later
// CroPad. PS Vita retail 3.65, experimental Classic HID device.
// SceBt transport ABI and frame layout adapted from ironmanx75/vitaplay-release
// vitabt/plugin/vitaplaybt.c (GPL-3.0). See NOTICE. No firmware files included.
#ifdef HOST_TEST
#include "../tests/mock.h"
#else
#include <psp2kern/kernel/modulemgr.h>
#include <psp2kern/kernel/threadmgr.h>
#include <psp2kern/kernel/sysroot.h>
#include <psp2kern/kernel/sysclib.h>
#include <psp2kern/kernel/cpu.h>
#include <psp2kern/bt.h>
#include <taihen.h>
#endif
#include <stdatomic.h>
#include "pad.h"
#include "layout.h"
#include "driver_init.h"
#include "rate.h"
#include "pc.h"

static int (*bt_lock)(void);
static void (*bt_unlock)(void);
static void *(*lookup)(void *, int, u32, u32);
static int (*write_l2)(void *, int, const char *, const void *, int);
static void *bt_state;
static _Atomic u32 nid;
static tai_hook_ref_t ref;
enum { STOPPED, RUNNING, INITIALIZING, STOPPING, STOPPING_PC, STOPPING_RECONNECT, CLEANUP_FAILED };
static SceUID hook = -1;
static _Atomic int active, scan_rc, cb_status, session_error, quit;
static _Atomic u32 heartbeat;
static _Atomic bool polled;
static u32 keys, sticks, enable, generation;
static Tap unreported;
static Pad pad;
static Extras staged;
static unsigned staged_mask;
static bool selected_ds;
// Only the worker issues the system connection request. No saved connection
// object or keys. One explicit START authorizes one specific host and profile.
typedef struct {
    int phase,code;
    bool fresh,once;
    u32 since,delay;
    u8 retries[3];
} Dial;
static Dial dial;
static PC last_good;
static bool removed;
static void fail_dial(int why){
    dial.phase=D_FAILED;dial.code=why;dial.once=false;
}
static u32 ds_power;
static Extras idle_ds(void){
    Extras x=rest_extras();
    x.f[0]=ds_power&CHARGING;
    x.f[1]=(ds_power&15u)<<28;
    return x;
}
static _Atomic u32 service_us = 4000u;
// Only the in-memory address explicitly selected for this window. A later
// connection still needs a fresh lookup + normal route checks + local consent.
static struct { u32 a,b,since; bool set,waiting; } previous;
static u32 scan_start;
static _Atomic int scanning, got_event;
static _Atomic unsigned remaining, returns, final_flags;
// Shared by the worker and receive path under take(). Never sleep with BT locked.
typedef struct { u32 start,at,delay,recovered; bool cooling; } Pressure;
static Pressure flow;
static unsigned tx_busy_count,tx_recovered,channel_retries;
static bool congested(int rc,u32 now){
    if((u32)rc<0x802f0b02u || (u32)rc>0x802f0b04u)return false;
    ++tx_busy_count;
    if(!flow.delay)flow.start=now;
    if(now-flow.start>=2000000u)return false;
    flow.at=now;
    flow.delay=!flow.delay?12000u:flow.delay>=48000u?80000u:flow.delay*2u;
    return true;
}
static void recovered_tx(u32 now){
    if(!flow.delay)return;
    ++tx_recovered;
    flow=(Pressure){.cooling=true,.recovered=now};
    pad.last=0;
}
static void invalidate_input(void) {
    flow=(Pressure){0};
    staged_mask=0;
    pad.extra=pad.previous_extra=staged=idle_ds();
    service_us = interval_us(POLL_IDLE);
    unreported = (Tap){0};
    generation = (generation + 1u) & GENERATION_MASK;
    keys = 8u << 16;
    sticks = CENTER;
    enable = 0;
}
static void wait_previous(void) {
    if (previous.set && !previous.waiting && active==RUNNING) {
        previous.waiting=true;
        previous.since=ksceKernelGetSystemTimeLow();
        remaining=RETURN_SEC;
        ++returns;
    }
}
static void clear_previous(void) {
    memset(&previous,0,sizeof previous);
    remaining=0;
}
static bool may_listen(void) { return scanning || previous.waiting; }
static bool previous_allows(u32 a,u32 b) {
    return !previous.set || (previous.a==a && previous.b==b);
}
static int lockword;
// The worker consumes one explicitly requested initialization stage at a time.
static _Atomic int init_request, init_result;
static _Atomic u32 init_detail;
static unsigned next_stage;
// Copy only our outgoing responses. Calling the transmitter directly from
// SceBt's receive path can re-enter the stack while it holds its own lock.
enum { OUT_LIMIT=12 };
static struct { u16 cid, length; u8 bytes[544]; } out[OUT_LIMIT];
static unsigned pending;
static int enqueue(void *unused, u16 cid, const u8 *d, int n) {
    if (!cid || !d || n<1 || n>544 || pending>=OUT_LIMIT) {
        session_error=-112;
        active = STOPPING;
        return -112;
    }
    out[pending].cid=cid;
    out[pending].length=(u16)n;
    memcpy(out[pending].bytes,d,n);
    ++pending;
    return 0;
}
// RX context and the looked-up TX object may be different objects.
// Never dereference a saved tag. The worker always uses a fresh locked lookup.
static uintptr_t peer_tag, tx_tag;
static u16 acl;
static struct {
    uintptr_t target;
    u32 a,b;
    u8 request[12];
    int confirmed, retry, second;
} echo;
static unsigned sequence;
enum { ECHO_SENT=0x4000, ECHO_OK=0x8000, ECHO_OTHER=0x10000,
       ECHO_FAIL=0x20000, ECHO_AMBIGUOUS=0x40000, ECHO_EMPTY=0x80000,
       SECOND_SENT=0x100000, EMPTY_OK=0x200000, WRONG_LINK=0x400000,
       SDP_IN=0x800000, SDP_OUT=0x1000000, SDP_DATA=0x2000000,
       WANT_CTRL=0x4000000, WANT_INTR=0x8000000, SDP_ERROR=0x10000000 };
static u32 peer_a, peer_b;
static int linked;
// A media refusal is best effort. Never let it consume a HID queue slot.
static u8 media_reply[12];
static _Atomic int media_refusals, disconnect_result;
static bool confirmed_pc(void) {
    return linked && pad.armed && previous.set && !previous.waiting &&
           previous_allows(peer_a,peer_b) && !removed && !final_flags &&
           valid_pc(last_good) && same_pc(last_good,(PC){peer_a,peer_b,selected_ds});
}
static bool controller_link(void) {
    // A saved PC can negotiate media before its HID channels are ready.
    // Require a fresh route match for this explicit reconnect, never a scan.
    return confirmed_pc() || (linked && dial.once && dial.fresh && previous.set &&
           previous.waiting && previous_allows(peer_a,peer_b) && !removed && !final_flags);
}
// Per-window diagnostic bits only. Never log handles, pointers or MACs.
enum { EVENT=1, VALID_ADDR=2, REQUEST=4, LOCK_ERROR=8, NO_ADDR=16,
       NOT_FOUND=32, DIFFERENT=64, MATCHED=128, SENT=256, LOST=512,
       EXPIRED_REQUEST=1024, RETAINED=2048, READ_ERROR=4096, ZERO_ADDR=8192 };
static _Atomic unsigned route, first_psm;
static u32 request_time;
static u32 last_tx;
static bool send_neutral;
static int take(void) { return __atomic_exchange_n(&lockword, 1, __ATOMIC_ACQUIRE) == 0; }
static void drop(void) { __atomic_store_n(&lockword, 0, __ATOMIC_RELEASE); }
static int wire(void *conn, u16 cid, const u8 *d, int n) {
    if (!conn || !cid || n <= 0 || n > 544)
        return -1;
    return write_l2(conn, cid, "#", d, n);
}
static void forget(void) {
    if(dial.once && active==RUNNING)fail_dial(-151);
    dial.fresh=false;
    wait_previous();
    invalidate_input();
    pending=0;
    media_reply[1]=0;
    peer_tag = tx_tag = 0;
    acl = 0;
    memset(&echo,0,sizeof echo);
    peer_a = peer_b = 0;
    linked = 0;
    last_tx = 0;
    reset(&pad);
    pad.ds=selected_ds;
    pad.extra=pad.previous_extra=idle_ds();
}
// Only the selected profile during the explicit discovery window. Never dereference a cached peer.
// No radio calls, allocation, or waiting inside the receive callback.
static int rx(void *conn, const u8 *f, int n) {
    int used = 0;
    if (active == RUNNING && conn && f && n >= 8 && n <= 680) {
        int len = f[4] + 256 * f[5];
        u16 cid = f[6] + 256 * f[7];
        if (len + 8 == n && take()) {
            u16 h = (f[0] | (f[1]<<8)) & 0x0fff;
            if (active==RUNNING && echo.target && !linked && !echo.confirmed && !echo.retry && cid==1 && len>=4 &&
                f[8]==9 && f[9]==echo.request[1]) {
                // Leave unrelated responses for the native stack.
                if(!peer_tag && dial.once && dial.fresh && previous.waiting &&
                   ((len==12 && !memcmp(f+10,echo.request+2,10)) ||
                    (len==4 && !f[10] && !f[11]))){
                    // Bind the incoming object only to this request. A second
                    // challenge on the same ACL is required for an empty echo.
                    peer_tag=(uintptr_t)conn;
                    request_time=ksceKernelGetSystemTimeLow();
                    acl=h;
                }
                if (!peer_tag || h!=acl) route|=WRONG_LINK;
                else if (len==12 && !memcmp(f+10,echo.request+2,10)) {
                    route|=ECHO_OK;
                    echo.confirmed=1;
                    used=1;
                } else if (len==4 && !f[10] && !f[11] && may_listen()) {
                    route|=ECHO_EMPTY;
                    if (echo.second) {
                        echo.confirmed=1;
                        route|=EMPTY_OK|ECHO_OK;
                    } else echo.retry=1;
                    used=1;
                } else route|=ECHO_OTHER;
            }
            // Only a new standalone AVDTP Connection Request from the active
            // game PC. Never claim a different ACL or an existing audio stream.
            if (!used && active==RUNNING && cid==1 && len==8 && f[8]==2 && f[9] &&
                f[10]==4 && !f[11] && f[12]==0x19 && !f[13] && (f[14]+256*f[15])>=64 &&
                peer_tag==(uintptr_t)conn && h==acl && controller_link() && !media_reply[1]) {
                // L2CAP Connection Response: PSM not supported, echo the source CID.
                u8 reply[]={3,f[9],8,0,0,0,f[14],f[15],2,0,0,0};
                memcpy(media_reply,reply,sizeof reply);
                used=1;
            }
            if (!used && active == RUNNING &&
                (peer_tag ? (acl==h && (peer_tag==(uintptr_t)conn || echo.confirmed)) : may_listen()) &&
                claim(&pad, cid, f + 8, len)) {
                if (!peer_tag) {
                    acl=h;
                    request_time=ksceKernelGetSystemTimeLow();
                    route |= REQUEST;
                    if (!first_psm && cid==1 && len>=8 && f[8]==2)
                        first_psm = f[12] | ((unsigned)f[13]<<8);
                }
                if (!peer_tag) peer_tag = (uintptr_t)conn;
                int before=state(&pad);
                used = receive(&pad, NULL, enqueue, cid, f + 8, len);
                int after=state(&pad);
                if (pad.unplugged) {
                    // Host explicitly removed the virtual cable. No passive return.
                    invalidate_input();
                    if(linked && previous.set && previous_allows(peer_a,peer_b)){
                        removed=true;last_good=(PC){peer_a,peer_b,selected_ds};
                    }
                    dial.once=false;
                    clear_previous();
                    final_flags=UNPLUGGED;
                    active=STOPPING;
                } else if ((before & ~after) & (CONTROL|INTERRUPT)) {
                    invalidate_input();
                    // Never let a queued GET_REPORT reach a re-used control CID.
                    unsigned keep=0;
                    for(unsigned i=0;i<pending;i++){
                        if(out[i].cid!=1 && out[i].cid!=pad.ch[0].peer)continue;
                        if(i!=keep)out[keep]=out[i];
                        ++keep;
                    }
                    pending=keep;
                    wait_previous();
                } else if ((before ^ after) & PAUSED) {
                    invalidate_input();
                    send_neutral=true;
                    last_tx=0;
                }
                if (pad.ch[0].in) route|=SDP_IN;
                if (pad.ch[0].out) route|=SDP_OUT;
                if (cid==0x78) route|=SDP_DATA;
                if (pad.ch[1].peer) route|=WANT_CTRL;
                if (pad.ch[2].peer) route|=WANT_INTR;
            }
            drop();
        }
    }
    if (used)
        return 0;
    return TAI_CONTINUE(int, ref, conn, f, n);
}
static int cb(int a, int b, int c, void *d) { return 0; }
typedef struct {
    u32 a, b, at;
} Address;
static Address seen[16];
static unsigned head;
static void remember(u32 a, u32 b) {
    if (!a && !b) { route |= ZERO_ADDR; return; }
    route |= VALID_ADDR;
    u32 at=ksceKernelGetSystemTimeLow();
    for (int i = 0; i < 16; i++)
        if (seen[i].a == a && seen[i].b == b) { seen[i].at=at; return; }
    seen[head++ % 16] = (Address){a, b, at};
}
// Keep only recent event addresses across manual search windows.
// A candidate is never used for transmission until the stack confirms
// the exact same live connection as the incoming request.
static unsigned begin_window(u32 now) {
    route=first_psm=0;
    got_event=0;
    unsigned count=0;
    for(int i=0;i<16;++i) {
        if (now-seen[i].at>180000000u) seen[i]=(Address){0};
        if (seen[i].a || seen[i].b) ++count;
    }
    if(count) route|=RETAINED;
    return count;
}
// A disconnect must not be discarded just because POLL owns the app lock.
// The worker retries it before consuming another event or doing any I/O.
static SceBtEvent deferred;
static bool events(void) {
    for (int i=0;i<8;i++) {
        SceBtEvent ev=deferred;
        if(!ev.id){
            int r=ksceBtReadEvent(&ev,1);
            if(r<0)route|=READ_ERROR;
            if(r<=0)break;
        }
        if(ev.id==5){
            if(!take()){deferred=ev;return false;}
            deferred=(SceBtEvent){0};
            route|=EVENT;got_event=1;remember(ev.mac0,ev.mac1);
            if(dial.once && previous.waiting && previous_allows(ev.mac0,ev.mac1)){
                dial.fresh=true;
                if(dial.phase==D_START)dial.phase=D_ACL;
            }
            drop();
        }
        if(ev.id==6){
            if(!take()){deferred=ev;return false;}
            deferred=(SceBtEvent){0};
            route|=LOST;
            if(dial.once && previous.waiting && previous_allows(ev.mac0,ev.mac1)){
                dial.fresh=false;
                if(dial.phase!=D_START)fail_dial(-151);
            }
            for(int j=0;j<16;j++)
                if(seen[j].a==ev.mac0 && seen[j].b==ev.mac1)seen[j]=(Address){0};
            if((linked && peer_a==ev.mac0 && peer_b==ev.mac1) ||
               (echo.target && echo.a==ev.mac0 && echo.b==ev.mac1)) forget();
            drop();
        }
    }
    return true;
}

// Give a saved Windows DS4 host a head start, including when its Bluetooth
// link predates CroPad. Never wait for the timer if the host opens the channel.
enum { DS4_PAGE_US=800000, DS4_CONTROL_US=900000, DS4_INPUT_US=350000 };
static void open_saved_channels(void *conn,u32 now) {
    static const u32 backoff[]={750000u,2000000u,4000000u};
    int flags=state(&pad);
    int i=!(flags&CONTROL) ? 1 : !(flags&INTERRUPT) ? 2 : 0;
    int phase=i==1 ? D_CTRL : i==2 ? D_INTR : D_READY;
    if(dial.phase!=phase){
        dial.phase=phase;
        dial.since=now;
        dial.delay=!selected_ds || !i ? 0 : i==1 ? DS4_CONTROL_US : DS4_INPUT_US;
    }
    if(!i)return;
    Channel *ch=&pad.ch[i];
    if(ch->peer || ch->requested){
        dial.delay=0;
        return;
    }
    if(ch->refused){
        // Result 4 is transient. A control-channel retry must not consume
        // the interrupt channel's budget. The overall dial deadline still applies.
        if(ch->refused!=4 || dial.retries[i]>=(selected_ds ? 3 : 2)){
            fail_dial(ch->refused);
            return;
        }
        ch->refused=0;
        dial.since=now;
        dial.delay=backoff[dial.retries[i]++];
    }
    if(now-dial.since<dial.delay)return;
    if(dial.retries[i])++channel_retries;
    dial.delay=0;
    int rc=request_hid(&pad,conn,wire,i);
    if(rc<0)fail_dial(rc);
}

static int dial_status(void) {
    if(dial.once && dial.delay && (dial.phase==D_CTRL || dial.phase==D_INTR))
        return dial.retries[dial.phase==D_CTRL ? 1 : 2] ? D_RETRY : D_HOST;
    return dial.phase;
}

static bool busy_saved_ds4(void) {
    return selected_ds && dial.phase==D_FAILED && dial.code==4 && dial.fresh &&
           previous.set && previous.waiting && previous_allows(peer_a,peer_b) &&
           linked && !pad.armed && !pad.suspended && !removed && !final_flags &&
           (state(&pad)&(CONTROL|INTERRUPT))!=(CONTROL|INTERRUPT);
}

static void tick(u32 now, int stopping) {
    if (!take()) return;
    if (peer_tag && !linked && !stopping && (int32_t)(now-request_time)>5000000) {
        route |= EXPIRED_REQUEST;
        forget();
    }
    PC release={0};
    bool initiating=dial.once && dial.fresh && previous.waiting && !stopping;
    int have_peer = peer_tag != 0 || initiating;
    drop();
    if (!have_peer) return;
    // The stack lock protects connection lifetime. Do not retain the returned object.
    if (bt_lock() != 0) { route|=LOCK_ERROR; return; }
    if (!take()) {
        bt_unlock();
        return;
    }
    initiating=dial.once && dial.fresh && previous.waiting && !stopping;
    if ((!peer_tag && !initiating) || (!stopping && active != RUNNING))
        goto end;
    void *conn = NULL;
    if (linked) {
        conn = lookup(bt_state, 1, peer_a, peer_b);
        if (!conn || (uintptr_t)conn != tx_tag) {
            forget();
            goto end;
        }
    } else {
        if (stopping) goto end;
        int any=0, candidates=0;
        Address dest={0};
        void *target=NULL;
        for (int i=0; i<16; i++) {
            Address v=seen[i];
            if ((!v.a && !v.b) || !previous_allows(v.a,v.b)) continue;
            any=1;
            void *found=lookup(bt_state,1,v.a,v.b);
            if (!found) { route|=NOT_FOUND; continue; }
            if (((uintptr_t)found==peer_tag && !echo.target) ||
                (echo.confirmed && (uintptr_t)found==echo.target && v.a==echo.a && v.b==echo.b)) {
                conn=found;
                tx_tag=(uintptr_t)found;
                peer_a=v.a; peer_b=v.b; linked=1;
                route|=MATCHED;
                break;
            }
            route|=DIFFERENT;
            ++candidates; dest=v; target=found;
        }
        if (!any) route|=NO_ADDR;
        if (echo.target && !linked && (candidates!=1 ||
            (uintptr_t)target!=echo.target || dest.a!=echo.a || dest.b!=echo.b)) {
            route|=ECHO_AMBIGUOUS;
            forget();
            goto end;
        }
        if (!linked) {
            // One additional probe only after a valid empty response. Never send input
            // or SDP data without a match. No cached-pointer fallback.
            if (candidates>1) route|=ECHO_AMBIGUOUS;
            if (candidates==1 && (!echo.target || echo.retry) && may_listen() && (pending||initiating) &&
                now-dest.at < 180000000u) {
                if (echo.retry) {
                    echo.retry=0;
                    echo.second=1;
                }
                unsigned serial=++sequence;
                echo.target=(uintptr_t)target;
                echo.a=dest.a; echo.b=dest.b;
                u8 msg[12]={8,(u8)(192+(serial%48)),8,0,'C','P','2','7',
                            now,now>>8,now>>16,now>>24};
                memcpy(echo.request,msg,sizeof msg);
                if(initiating)dial.phase=D_ECHO;
                int rc=wire(target,1,echo.request,sizeof echo.request);
                route|=rc<0 ? ECHO_FAIL : ECHO_SENT;
                if (echo.second && rc>=0) route|=SECOND_SENT;
                if(rc<0) {session_error=rc; active=STOPPING;}
            }
            goto end;
        }
    }
    if(!stopping && flow.delay && now-flow.at<flow.delay)goto end;
    for (unsigned i=0; !stopping && i<pending; i++) {
        int sent = wire(conn,out[i].cid,out[i].bytes,out[i].length);
        if(sent>=0) route|=SENT;
        if(out[i].cid==pad.ch[0].peer && out[i].bytes[0]==1) route|=SDP_ERROR;
        if (sent<0) {
            if(congested(sent,now)){
                // Keep only unsent replies in protocol order.
                if(i)for(unsigned j=i;j<pending;j++)out[j-i]=out[j];
                pending-=i;
                goto end;
            }
            session_error=sent;
            active = STOPPING;
            pending=0;
            goto end;
        }
    }
    if(!stopping && pending && !pad.armed)recovered_tx(now);
    pending=0;
    if(!stopping && dial.once && previous.waiting && linked &&
       previous_allows(peer_a,peer_b) && !pad.armed && !pad.suspended)
        open_saved_channels(conn,now);
    if (!stopping && enable && !pad.suspended &&
        (state(&pad) & (CONTROL | INTERRUPT)) == (CONTROL | INTERRUPT)) {
        previous.set=true;
        previous.a=peer_a;
        previous.b=peer_b;
        previous.waiting=false;
        dial.once=false;dial.phase=D_IDLE;
        remaining=0;
        enable = 0;
        pad.armed = true;
        send_neutral=true;
        last_tx = 0;
    }
    if (pad.armed && !pad.suspended) {
        if(!stopping && !send_neutral && !flow.delay && flow.cooling){
            u32 age=now-flow.recovered;
            if(age>=10000000u)flow.cooling=false;
            else if(now-last_tx<(age<2000000u?16000u:8000u))goto end;
        }
        if (stopping || send_neutral) unreported = (Tap){0};
        Packet v = (stopping || send_neutral) ? neutral() :
                   packet(consume_tap(&unreported, keys, now), sticks);
        if(stopping || send_neutral)pad.extra=idle_ds();
        bool new_extra=pad.ds && (pad.was_extended!=!!pad.proto.extended ||
            memcmp(&pad.extra,&pad.previous_extra,sizeof(Extras)));
        u32 interval=(pad.ds && pad.proto.extended)?8000u:50000u;
        if (stopping || send_neutral || flow.delay || new_extra || memcmp(&v, &pad.input, sizeof v) || now - last_tx >= interval) {
            pad.delta_us=last_tx?now-last_tx:4000u;
            Ds4State before=pad.proto;
            int sent=report(&pad, conn, wire, v);
            if (sent >= 0) {
                if(!stopping && !pad.suspended && previous.set && previous_allows(peer_a,peer_b))
                    last_good=(PC){peer_a,peer_b,selected_ds};
                if(!stopping)recovered_tx(now);
                last_tx=now;send_neutral=false;
            }
            else if (!stopping && !pad.suspended) {
                pad.proto=before;
                if(congested(sent,now))goto end;
                session_error=sent;
                final_flags=TX_LOST;
                active=STOPPING;
            }
        }
    }
    if (!stopping && media_reply[1]) {
        if (controller_link() && wire(conn,1,media_reply,sizeof media_reply)>=0) ++media_refusals;
        media_reply[1]=0;
    }
    if (stopping) {
        // The locked lookup above must still match this confirmed session.
        // An app-supplied address or a scan match alone is insufficient.
        if (active==STOPPING_PC && confirmed_pc()) release=last_good;
        // Explicit X after repeated DS4 refusals only. Require a fresh,
        // verified route to the exact saved PC even on this failed attempt.
        else if(active==STOPPING_RECONNECT && busy_saved_ds4())
            release=(PC){peer_a,peer_b,selected_ds};
        else if (previous.set && !final_flags) remember(peer_a,peer_b);
        for (int i = 2; i >= 0; i--) {
            u16 id = pad.ch[i].peer;
            if (!id)
                continue;
            u8 bye[] = {6, (u8)(100 + i), 4, 0, id & 255, id >> 8, (u8)(0x78 + i), 0};
            wire(conn, 1, bye, 8);
        }
        pad.armed = false;
    }
end:
    drop();
    bt_unlock();
    // SceBt can take its own lock. Request release only after neutral and
    // channel close, outside both locks, without deleting the pairing.
    if (valid_pc(release)) {
        int rc=ksceBtStartDisconnect(release.a,release.b);
        disconnect_result=rc<0 ? rc : 0;
        if (rc>=0) for(int j=0;j<16;j++)
            if(seen[j].a==release.a && seen[j].b==release.b) seen[j]=(Address){0};
    }
}
static int timed_out(u32 now) {
    // Let the app persist the final startup record before the first live input sample.
    return (int32_t)(now - heartbeat) > (polled ? 250000 : 3000000);
}
// Page only a previously confirmed, explicitly requested computer. A normal
// pairing window and a passive return never call StartConnect. No lock is
// held when entering the system pairing manager.
static void page_saved(u32 a,u32 b){
    if(active!=RUNNING)return;
    int rc=ksceBtStartConnect(a,b);
    // Worker owns this result. Never wait in the RX hook.
    while(!take()){
#ifndef HOST_TEST
        ksceKernelDelayThread(500);
#else
        return;
#endif
    }
    if(active==RUNNING && dial.once && previous.waiting && previous_allows(a,b)){
        dial.code=rc;
        if((u32)rc==0x802f020au){
            // Already connected: still require a fresh lookup and route proof.
            remember(a,b);dial.fresh=true;
        }else if(rc<0 && (u32)rc!=0x802f0204u)fail_dial(rc);
    }
    drop();
}
static void service(u32 now) {
    if(timed_out(now)){active=STOPPING;return;}
    if(!events() || !take())return;
    if(active!=RUNNING){drop();return;}
    unsigned elapsed=now-scan_start;
    bool discover_expired=elapsed>=SEARCH_SEC*1000000u;
    bool page=false;
    u32 page_a=0,page_b=0;
    if(dial.once && previous.waiting && !linked && !dial.fresh &&
       dial.phase==D_START && polled && elapsed>=(selected_ds ? DS4_PAGE_US : 150000u)){
        dial.phase=D_ACL;
        page=true;page_a=previous.a;page_b=previous.b;
    }
    bool close_scan=scanning && (discover_expired || previous.set);
    bool ready=linked && (state(&pad)&(CONTROL|INTERRUPT))==(CONTROL|INTERRUPT);
    if(previous.waiting) {
        // RX may have recorded the transition just after the worker sampled now.
        int32_t age=(int32_t)(now-previous.since);
        unsigned dt=age<0?0u:(u32)age;
        unsigned timeout=dial.phase==D_IDLE?RETURN_SEC:DIAL_SEC;
        if(dt>=timeout*1000000u && !ready){
            if(dial.once)fail_dial(dial.code<0 && (u32)dial.code!=0x802f020au?dial.code:-152);
            active=STOPPING;
        }
        remaining=dt>=timeout*1000000u?0:timeout-dt/1000000u;
    } else if(!previous.set){
        remaining=discover_expired?0:SEARCH_SEC-elapsed/1000000u;
        // An open SDP channel by itself must not hold the window forever.
        if(discover_expired && !ready)active=STOPPING;
    }
    drop();
    if(page)page_saved(page_a,page_b);
    if(close_scan && active==RUNNING) {
        int rc=ksceBtSetInquiryScan(0);
        if(rc<0){session_error=rc;active=STOPPING;return;}
        scanning=0;
    }
    if(active==RUNNING)tick(now,0);
}
#ifndef HOST_TEST
static SceUID callback = -1, thread = -1;
static int registered;
static tai_module_info_t bt_module;
static SceKernelModuleInfo bt_segments;
static int init_bt(unsigned step) {
    int rc;
    switch (step) {
    case BT_CONFIG:
        rc = ksceBtGetConfiguration();
        init_detail = (u32)rc;
        return rc == 9 ? 0 : rc < 0 ? rc : -102;
    case BT_FIRMWARE:
        init_detail = (u32)ksceKernelSysrootGetSystemSwVersion();
        return init_detail >> 16 == 0x365 ? 0 : -105;
    case BT_TAI_MODULE:
        bt_module = (tai_module_info_t){.size = sizeof bt_module};
        rc = taiGetModuleInfoForKernel(KERNEL_PID, "SceBt", &bt_module);
        init_detail = bt_module.module_nid;
        if (rc < 0)
            return rc;
        if (bt_module.module_nid != 0x67E0C2EBu)
            return -106;
        nid = bt_module.module_nid;
        return 0;
    case BT_SEGMENTS:
        bt_segments = (SceKernelModuleInfo){.size = sizeof bt_segments};
        rc = ksceKernelGetModuleInfo(KERNEL_PID, bt_module.modid, &bt_segments);
        init_detail = bt_segments.segments[0].memsz;
        if (rc < 0)
            return rc;
        if (memcmp(bt_segments.module_name, "SceBt", sizeof "SceBt") ||
            !bt_segments.segments[0].vaddr || !bt_segments.segments[1].vaddr ||
            ((uintptr_t)bt_segments.segments[1].vaddr & 3) ||
            bt_segments.segments[0].memsz != 0x21484u ||
            bt_segments.segments[1].memsz != 0x473D0u)
            return -106;
        return 0;
    case BT_LAYOUT: {
        void *text = bt_segments.segments[0].vaddr;
        init_detail = bt_segments.segments[1].memsz;
        if (!layout365(text, bt_segments.segments[0].memsz))
            return -107;
        uintptr_t code = (uintptr_t)text;
        bt_lock = (void *)(code + 0x1b6b5);
        bt_unlock = (void *)(code + 0x1b7a1);
        lookup = (void *)(code + 0x11421);
        write_l2 = (void *)(code + 0x109ed);
        bt_state = (u8 *)bt_segments.segments[1].vaddr + 0x10;
        return 0;
    }
    case BT_CALLBACK_CREATE:
        callback = ksceKernelCreateCallback("CroPadBt141", 0, cb, NULL);
        init_detail = (u32)callback;
        return callback < 0 ? callback : 0;
    case BT_CALLBACK_REGISTER:
        rc = ksceBtRegisterCallback(callback, 0, ~0u, ~0u);
        cb_status = rc;
        registered = rc >= 0;
        return rc < 0 ? rc : 0;
    case BT_EVENTS_ONLY:
        init_detail = begin_window(ksceKernelGetSystemTimeLow());
        return 0;
    case BT_HOOK:
        hook = taiHookFunctionOffsetForKernel(KERNEL_PID, &ref, bt_module.modid, 0, 0x6558, 1, rx);
        init_detail = (u32)hook;
        return hook < 0 ? hook : 0;
    case BT_SCAN:
        if(dial.once){scan_rc=0;scanning=0;return 0;}
        rc = ksceBtSetInquiryScan(1);
        scan_rc = rc;
        scanning = rc >= 0;
        return rc < 0 ? rc : 0;
    case BT_COMMIT:
        scan_start = ksceKernelGetSystemTimeLow();
        remaining=dial.once?DIAL_SEC:SEARCH_SEC;
        if(dial.once)previous.since=scan_start;
        heartbeat = scan_start;
        return 0;
    default:
        return -9;
    }
}

static int detach_bt(void) {
    int error = 0;
    if (scanning) {
        int rc = ksceBtSetInquiryScan(0);
        if (rc < 0)
            error = rc;
        else
            scanning = 0;
    }
    if (hook >= 0) {
        int rc = taiHookReleaseForKernel(hook, ref);
        if (rc < 0)
            error = rc;
        else
            hook = -1;
    }
    if (registered) {
        int rc = ksceBtUnregisterCallback(callback);
        if (rc < 0)
            error = rc;
        else
            registered = 0;
    }
    // A callback still registered with SceBt must remain valid.
    if (!registered && callback >= 0) {
        int rc = ksceKernelDeleteCallback(callback);
        if (rc < 0)
            error = rc;
        else
            callback = -1;
    }
    return error;
}

static int worker(SceSize size, void *arg) {
    while (!quit) {
        int phase = active;
        if (phase == STOPPED || phase == CLEANUP_FAILED) {
            ksceKernelDelayThread(20000);
            continue;
        }
        u32 now = ksceKernelGetSystemTimeLow();
        if (phase == INITIALIZING) {
            int request = init_request;
            if ((int32_t)(now - heartbeat) > 15000000) {
                session_error = -119;
                active = STOPPING;
            } else if (request && active == INITIALIZING) {
                init_detail = 0;
                int rc = init_bt((unsigned)request);
                while (!take())
                    ksceKernelDelayThread(1000);
                init_request = 0;
                ++next_stage;
                if (rc < 0) {
                    session_error = rc;
                    active = STOPPING;
                } else if (request == BT_COMMIT) {
                    int expected = INITIALIZING;
                    atomic_compare_exchange_strong(&active, &expected, RUNNING);
                }
                init_result = rc;
                drop();
            }
        } else if (phase == RUNNING) {
            service(now);
        }
        if (active == STOPPING || active == STOPPING_PC || active == STOPPING_RECONNECT) {
            if (hook >= 0 && !deferred.id)
                tick(now, 1);
            int rc = detach_bt();
            while (!take())
                ksceKernelDelayThread(1000);
            clear_previous();
            deferred=(SceBtEvent){0};
            forget();
            init_request = 0;
            if (rc < 0)
                session_error = rc;
            if (init_result == INIT_BUSY)
                init_result = session_error < 0 ? session_error : -119;
            active = rc < 0 ? CLEANUP_FAILED : STOPPED;
            drop();
        }
        u32 delay = 4000u;
        if (phase == RUNNING && active == RUNNING)
            delay = worker_delay(service_us, ksceKernelGetSystemTimeLow() - now);
        ksceKernelDelayThreadCB(delay);
    }
    return 0;
}
#endif
// Only fixed-width values cross the app interface. No pointers or general-purpose Bluetooth API.
static int dispatch(int op, u32 b, u32 a) {
    char title[32] = {0};
    if (ksceKernelGetProcessTitleId(ksceKernelGetProcessId(), title, sizeof title) < 0 ||
        memcmp(title, TITLEID, 10))
        return -100;
    if (op == REMAINING) return (int)remaining;
    if (op == RETURNS) return (int)returns;
    if (op == ROUTE) return (int)route;
    if (op == FIRST_PSM) return (int)first_psm;
    if (op == ABI)
        return DRIVER_ABI;
    if (op == BT_NID)
        return (int)nid;
    if (op == IDLE)
        return active == STOPPED;
    if (op == INIT_RESULT)
        return init_result;
    if (op == INIT_DETAIL)
        return (int)init_detail;
    if (op == PC_DISCONNECT) return disconnect_result;
    if (op == MEDIA_REFUSALS) return media_refusals;
    if (op == END) {
        int phase = active;
        while (phase == RUNNING || phase == INITIALIZING) {
            int stop=phase!=RUNNING ? STOPPING : b==END_PC ? STOPPING_PC :
                     b==END_RECONNECT ? STOPPING_RECONNECT : STOPPING;
            if (atomic_compare_exchange_weak(&active, &phase, stop))
                break;
        }
        return 0;
    }
    if (op == SCANRC)
        return scan_rc;
    if (op == LASTERR && session_error < 0)
        return session_error;
    if (op == POLL && active == RUNNING) {
        heartbeat = ksceKernelGetSystemTimeLow();
        polled = true;
    }
    // A transient busy indication is a protocol value, not a negative OS return.
    if (!take())
        return (op==POLL || op==ARM || op==RESUME_PC) ? POLL_BUSY : -11;
    int phase = active;
    if(op==TARGET){
        int rc=-10;
        if(phase==INITIALIZING && next_stage==BT_CONFIG && !init_request &&
           !dial.once && valid_pc((PC){b,a,selected_ds})){
            previous.a=b;previous.b=a;previous.set=true;previous.waiting=true;
            previous.since=ksceKernelGetSystemTimeLow();
            dial=(Dial){.phase=D_START,.once=true};
            rc=0;
        }
        drop();return rc;
    }
    if(op==DIAL_STATUS || op==DIAL_CODE){
        int rc=op==DIAL_STATUS?dial_status():dial.code;
        drop();return rc;
    }
    if(op>=SAVED_STATE && op<=ADDR2_HI){
        int rc=-10;
        if(phase==STOPPED){
            if(op==SAVED_STATE)rc=removed?2:valid_pc(last_good)?1:0;
            else if(valid_pc(last_good)){
                u32 word=op<=ADDR_HI?last_good.a:last_good.b;
                rc=(op==ADDR_LO||op==ADDR2_LO)?(int)(word&65535u):(int)(word>>16);
            }
        }
        drop();return rc;
    }
    unsigned sub=(unsigned)op&255u;
    if(sub>=DS_FINGERS && sub<=DS_MOTION_B) {
        // The entire extra sample is committed only by the next POLL.
        // Reject stale epochs and writes outside the confirmed live session.
        if(phase!=RUNNING || !pad.ds || !pad.armed || pad.suspended ||
           ((unsigned)op>>8)!=generation){drop();return -10;}
        if(sub==DS_FINGERS){
            staged=rest_extras();staged.f[0]=b;staged.f[1]=a;
            staged_mask=1;
        }else if(sub==DS_MOTION_A && staged_mask==1){
            staged.motion[0]=b;staged.motion[1]=a;staged_mask=3;
        }else if(sub==DS_MOTION_B && staged_mask==3){
            staged.motion[2]=b;staged_mask=7;
        }else{drop();return -10;}
        drop();return 0;
    }
    if (op == OPEN || op == INIT_RUN) {
        int rc = -101;
        if (op == OPEN && phase == STOPPED && !quit) {
            clear_previous();
            deferred=(SceBtEvent){0};
            final_flags=returns=0;
            disconnect_result=1; // No confirmed PC released.
            media_refusals=0;
            tx_busy_count=tx_recovered=channel_retries=0;
            flow=(Pressure){0};
            dial=(Dial){0};last_good=(PC){0};removed=false;
            selected_ds=b==1;
            ds_power=a&(CHARGING|15u);
            forget();
            session_error = scan_rc = cb_status = 0;
            keys = 8u << 16;
            sticks = CENTER;
            next_stage = BT_CONFIG;
            init_result = 0;
            init_detail = 0;
            polled = false;
            heartbeat = ksceKernelGetSystemTimeLow();
            active = INITIALIZING;
            rc = 0;
        } else if (op == INIT_RUN && phase == INITIALIZING &&
                   !init_request && init_result == 0 && b == next_stage && b <= BT_COMMIT) {
            init_result = INIT_BUSY;
            heartbeat = ksceKernelGetSystemTimeLow();
            init_request = (int)b;
            rc = 0;
        }
        drop();
        return rc;
    }
    if (op == POLL) {
        if (phase != RUNNING) {
            int rc = phase == INITIALIZING ? STARTING :
                     phase==CLEANUP_FAILED ? -117 :
                     final_flags ? (int)(EXPIRED|final_flags) :
                     session_error < 0 ? session_error : EXPIRED;
            drop();
            return rc;
        }
        bool live=pad.armed && !pad.suspended && poll_generation(b)==generation;
        u32 next = live ? b & 0xf0fffu : 8u << 16;
        unsigned rate = live ? poll_rate(b) : POLL_IDLE;
        if (rate == POLL_IDLE) unreported = (Tap){0};
        else capture_tap(&unreported, keys, next, heartbeat);
        if(pad.ds){
            pad.extra=idle_ds();
            if(rate && (staged_mask&1u)){
                ds_power=(staged.f[0]&CHARGING)|(staged.f[1]>>28);
                pad.extra.f[0]=staged.f[0];pad.extra.f[1]=staged.f[1];
                if(staged_mask==7)pad.extra=staged;
            }
        }
        staged_mask=0;
        u32 period = interval_us(rate);
        if(pad.ds && period<4000u)period=4000u;
        if (service_us != period) service_us = period;
        keys = next;
        sticks=live ? a : CENTER;
    }
    int rc = 0;
    int st = state(&pad) | (linked ? LINK : 0);
    switch (op) {
    case RESUME_PC:
        if(!dial.once || dial.phase!=D_READY || !previous.waiting ||
           !previous_allows(peer_a,peer_b)){rc=-10;break;}
        // fall through
    case ARM:
        if (active==RUNNING && b==generation && !pad.armed && !pad.suspended &&
            (st & (CONTROL | INTERRUPT | LINK)) == (CONTROL | INTERRUPT | LINK)) {
            keys=8u<<16;
            sticks=CENTER;
            enable=1;
        }
        else
            rc = -10;
        break;
    case DS_STATUS:
        if(!pad.ds)rc=-1;
        else rc=(!!pad.proto.extended<<24) | (pad.proto.output.red<<16) |
                (pad.proto.output.green<<8) | pad.proto.output.blue;
        break;
    case TX_BUSY_COUNT: rc=tx_busy_count;break;
    case TX_RECOVERED: rc=tx_recovered;break;
    case CHANNEL_RETRIES: rc=channel_retries;break;
    case REPORTS:
        rc = pad.sent;
        break;
    case PEER:
        rc = linked ? (int)(peer_a & 65535) : -1;
        break;
    case LASTERR:
        rc = pad.last ? pad.last : cb_status;
        break;
    case COUNTS:
        rc = (pad.accepted & 0xffff) | ((pad.queries & 0x7fff) << 16);
        break;
    case POLL:
        rc = st | (int)(generation<<GENERATION_SHIFT) | (previous.waiting?RETURNING:0) |
             (scanning ? DISC : 0) | (got_event ? GOT_EVENT : 0) | (peer_tag ? GOT_REQUEST : 0);
        break;
    default:
        rc = -9;
    }
    drop();
    return rc;
}
#ifndef HOST_TEST
int cro141Call(int op, u32 b, u32 a) {
    u32 saved;
    ENTER_SYSCALL(saved);
    int answer = dispatch(op, b, a);
    EXIT_SYSCALL(saved);
    return answer;
}
int module_start(SceSize size, const void *args) {
    // Do not install on boot. Only the foreground launcher passes this opt-in argument.
    if (size != sizeof DRIVER_OPT_IN || !args || memcmp(args, DRIVER_OPT_IN, size))
        return SCE_KERNEL_START_FAILED;
    // No SceBt calls, module lookup or callback installation during module load.
    thread = ksceKernelCreateThread("CroPadWorker141", worker, 0x60, 0x4000, 0, 0x10000, NULL);
    if (thread < 0 || ksceKernelStartThread(thread, 0, NULL) < 0) {
        if (thread >= 0)
            ksceKernelDeleteThread(thread);
        thread=-1;
        return SCE_KERNEL_START_FAILED;
    }
    return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize size, const void *args) {
    if (!take())
        return SCE_KERNEL_STOP_FAIL;
    if (active != STOPPED) {
        drop();
        return SCE_KERNEL_STOP_FAIL;
    }
    quit = 1;
    drop();
    if (thread >= 0) {
        if (ksceKernelWaitThreadEnd(thread, NULL, NULL) < 0 ||
            ksceKernelDeleteThread(thread) < 0)
            return SCE_KERNEL_STOP_FAIL;
        thread = -1;
    }
    return SCE_KERNEL_STOP_SUCCESS;
}
#endif
