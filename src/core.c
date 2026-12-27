// SPDX-License-Identifier: GPL-3.0-or-later
#include "pad.h"
#ifdef __vita_kernel__
#include <psp2kern/kernel/sysclib.h>
#else
#include <string.h>
#endif
#define BASE 0x78
static unsigned le(const u8 *p) { return p[0] + 256u * p[1]; }
static void put(u8 *p, unsigned k) {
    p[0] = k;
    p[1] = k >> 8;
}
static int slot(int psm) { return psm == 1 ? 0 : psm == 17 ? 1 : psm == 19 ? 2 : -1; }
static bool up(const Channel *c) { return c->peer && c->in && c->out; }
void reset(Pad *p) {
    memset(p, 0, sizeof *p);
    p->input = neutral();
    p->extra=p->previous_extra=rest_extras();
    p->next_id = 160;
}
int state(const Pad *p) {
    return (p->queried ? SDP : 0) | (up(&p->ch[1]) ? CONTROL : 0) |
           (up(&p->ch[2]) ? INTERRUPT : 0) | (p->armed ? LIVE : 0) | (p->suspended ? PAUSED : 0);
}
static int sendbuf(Pad *p, void *ctx, Send send, u16 cid, const u8 *b, int n) {
    int rc = send(ctx, cid, b, n);
    if (rc < 0) {
        p->last = rc;
        p->errors++;
    }
    return rc;
}
static Ds4Input translate(Packet v, Extras x) {
    const u32 hat[]={DS4_BTN_UP, DS4_BTN_UP|DS4_BTN_RIGHT, DS4_BTN_RIGHT,
        DS4_BTN_RIGHT|DS4_BTN_DOWN, DS4_BTN_DOWN, DS4_BTN_DOWN|DS4_BTN_LEFT,
        DS4_BTN_LEFT, DS4_BTN_LEFT|DS4_BTN_UP};
    u32 b=le(v.v+2);
    Ds4Input in={0};
    in.buttons=(b&0xff8u)|((b&3u)<<1)|((b&4u)>>2);
    if(v.v[4]<8)in.buttons|=hat[v.v[4]];
    if(x.f[0]&SOFT_PS)in.buttons|=DS4_BTN_PS;
    if(x.f[0]&SOFT_CLICK)in.buttons|=DS4_BTN_TOUCHPAD;
    in.lx=v.v[5];in.ly=v.v[6];in.rx=v.v[7];in.ry=v.v[8];
    in.touch[0]=unpack_touch(x.f[0]);in.touch[1]=unpack_touch(x.f[1]);
    in.battery=x.f[1]>>28;
    in.charging=!!(x.f[0]&CHARGING);
    for(int i=0;i<3;i++){
        int16_t lo=(int16_t)x.motion[i], hi=(int16_t)(x.motion[i]>>16);
        if(i==0){in.gyro[0]=lo;in.gyro[1]=hi;}
        if(i==1){in.gyro[2]=lo;in.accel[0]=hi;}
        if(i==2){in.accel[1]=lo;in.accel[2]=hi;}
    }
    return in;
}
int report(Pad *p, void *ctx, Send send, Packet v) {
    if (!up(&p->ch[1]) || !up(&p->ch[2]) || !p->armed || p->suspended)
        return -1;
    u8 wire[DS4_MAX_PACKET];
    const u8 *data=v.v;
    int length=sizeof v.v;
    if(p->ds){
        Ds4Input in=translate(v,p->extra);
        length=ds4_make_input(&p->proto,&in,p->delta_us,wire);
        if(length>p->ch[2].mtu)return -1;
        data=wire;
    }
    int rc = sendbuf(p, ctx, send, p->ch[2].peer, data, length);
    if (rc >= 0) {
        p->sent++;
        p->input = v;
        p->previous_extra=p->extra;
        p->was_extended=p->proto.extended;
    }
    return rc;
}
// Leave unknown CIDs, service requests and compound signaling packets to the native stack.
bool claim(const Pad *p, u16 cid, const u8 *d, int n) {
    if (cid >= BASE && cid < BASE + 3)
        return p->ch[cid - BASE].peer != 0;
    if (cid != 1 || n < 8 || !d[1] || le(d + 2) != (unsigned)(n - 4))
        return false;
    if (d[0] == 2)
        return n == 8 && slot(le(d + 4)) >= 0 && le(d + 6) >= 64;
    if(d[0]==3 && n==12){
        int i=(int)le(d+6)-BASE;
        return i>=1 && i<=2 && p->ch[i].requested==d[1] && !p->ch[i].peer;
    }
    int i = (int)le(d + 4) - BASE;
    if (i < 0 || i > 2 || !p->ch[i].peer)
        return false;
    return d[0] == 4 || (d[0] == 5 && n >= 10 && d[1] == p->ch[i].id) ||
           (d[0] == 6 && n == 8 && le(d + 6) == p->ch[i].peer);
}
static int request_config(Pad *p, void *ctx, Send send, int i) {
    Channel *c = &p->ch[i];
    c->id = p->next_id++;
    if (!p->next_id)
        p->next_id = 160;
    u8 req[] = {4, c->id, 8, 0, 0, 0, 0, 0, 1, 2, 0xa0, 2};
    put(req + 4, c->peer);
    return sendbuf(p, ctx, send, 1, req, sizeof req);
}
// Called only by the worker after a saved host has been identified.
// Use the same local dynamic CIDs as inbound channels. One request at a time.
int request_hid(Pad *p,void *ctx,Send send,int i){
    if(i<1 || i>2 || p->ch[i].peer || p->ch[i].requested ||
       (i==2 && !up(&p->ch[1])))return -1;
    u8 token=p->next_id++;
    if(!p->next_id)p->next_id=160;
    u8 request[]={2,token,4,0,i==1?17:19,0,BASE+i,0};
    p->ch[i].requested=token;
    int rc=sendbuf(p,ctx,send,1,request,sizeof request);
    if(rc<0)p->ch[i].requested=0;
    return rc;
}
static void signal_rx(Pad *p, void *ctx, Send send, const u8 *d, int n) {
    u8 r[16] = {d[0] + 1, d[1], 0, 0};
    if(d[0]==3){
        int index=(int)le(d+6)-BASE;
        Channel *ch=&p->ch[index];
        unsigned result=le(d+8),peer=le(d+4);
        if(result==1)return; // Pending: await the final response with this identifier.
        ch->requested=0;
        if(result || peer<64 || le(d+10)){ch->refused=result?result:0xffff;return;}
        for(int j=0;j<3;j++)if(p->ch[j].peer==peer){ch->refused=0xffff;return;}
        *ch=(Channel){.peer=peer,.mtu=672};
        p->accepted++;
        request_config(p,ctx,send,index);
        return;
    }
    if (d[0] == 2) {
        int i = slot(le(d + 4));
        unsigned peer = le(d + 6);
        Channel *c = &p->ch[i];
        put(r + 2, 8);
        put(r + 6, peer);
        for (int j = 0; j < 3; j++) {
            if ((j != i && p->ch[j].peer == peer) || (j == i && c->peer && c->peer != peer)) {
                put(r + 8, 4);
                sendbuf(p, ctx, send, 1, r, 12);
                return;
            }
        }
        // A crossed incoming request supersedes only this channel's
        // outstanding request and any refusal queued for the worker.
        if (!c->peer)
            *c = (Channel){.peer = peer, .mtu = 672};
        put(r + 4, BASE + i);
        p->accepted++;
        if (sendbuf(p, ctx, send, 1, r, 12) >= 0 && !c->out)
            request_config(p, ctx, send, i);
        return;
    }
    int i = (int)le(d + 4) - BASE;
    Channel *c = &p->ch[i];
    if (d[0] == 4) {
        int minimum=(p->ds && i==2)?DS4_MAX_PACKET:48;
        int result = le(d + 6) ? 2 : 0, mtu = 672;
        for (int pos = 8; pos < n;) {
            if (n - pos < 2 || d[pos + 1] > n - pos - 2) {
                result = 2;
                break;
            }
            int type = d[pos] & 127, len = d[pos + 1];
            if (type == 1 && len == 2) {
                mtu = le(d + pos + 2);
                if (mtu < minimum)
                    result = 1;
            } else if (!(d[pos] & 128) && type != 2 && type != 3)
                result = 2;
            pos += 2 + len;
        }
        put(r + 2, result == 1 ? 10 : 6);
        put(r + 4, c->peer);
        put(r + 8, result);
        if (result == 1) {
            r[10] = 1;
            r[11] = 2;
            r[12] = minimum;
        }
        if (sendbuf(p, ctx, send, 1, r, result == 1 ? 14 : 10) >= 0 && !result) {
            c->in = 1;
            c->mtu = mtu;
        }
    } else if (d[0] == 5) {
        if (!le(d + 6) && !le(d + 8))
            c->out = 1;
    } else if (d[0] == 6) {
        put(r + 2, 4);
        memcpy(r + 4, d + 4, 4);
        sendbuf(p, ctx, send, 1, r, 8);
        *c = (Channel){0};
        if (i) {
            p->armed = p->suspended = false;
            p->input = neutral();
            if(p->ds && !p->ch[1].peer && !p->ch[2].peer)ds4_init(&p->proto);
        }
    }
}
static void control(Pad *p, void *ctx, Send send, const u8 *d, int n) {
    if (n < 1)
        return;
    u8 r[9] = {3};
    int len = 1;
    switch (d[0] >> 4) {
    case 1:
        switch (d[0] & 15) {
        case 3:
            p->suspended = true;
            p->input = neutral();
            break;
        case 4:
            p->suspended = false;
            break;
        case 5:
            p->unplugged = true;
            p->armed = p->suspended = false;
            p->input = neutral();
            p->ch[1] = (Channel){0};
            p->ch[2] = (Channel){0};
            break;
        }
        return;
    case 4:
        if ((d[0] & 3) != 1 || n < 2 || d[1] != 1) {
            r[0] = 2;
            break;
        }
        memcpy(r, p->input.v, 9);
        len = 9;
        if (d[0] & 8) {
            if (n < 4) {
                r[0] = 4;
                len = 1;
            } else if (le(d + 2) < 8)
                len = 1 + le(d + 2);
        }
        break;
    case 6:
        r[0] = 0xa0;
        r[1] = 1;
        len = 2;
        break;
    case 7:
        r[0] = (d[0] & 1) ? 0 : 3;
        break;
    case 8:
        r[0] = 0xa0;
        r[1] = p->idle;
        len = 2;
        break;
    case 9:
        if (n >= 2) {
            p->idle = d[1];
            r[0] = 0;
        } else
            r[0] = 4;
        break;
    default:
        break;
    }
    sendbuf(p, ctx, send, p->ch[1].peer, r, len);
}
static void ds_control(Pad *p,void *ctx,Send send,int channel,const u8 *d,int n){
    if(!n)return;
    unsigned type=d[0]>>4;
    if(d[0]==DS4_HIDP_OUTPUT){
        ds4_handle_interrupt(&p->proto,d,n);
        return;
    }
    if(type==1 || type==8 || type==9) {
        if(channel==1 || type==1)control(p,ctx,send,d,n);
        return;
    }
    if(type<4 || type>7)return;
    u8 r[DS4_MAX_PACKET]={0};
    int len=1;
    if(type==4 && (n<2 || ((d[0]&8) && n<4))) r[0]=4;
    else if(type==4 && (d[0]&3)==1){
        if(d[1]!=1 && d[1]!=0x11)r[0]=2;
        else{
            Ds4State st=p->proto;
            st.extended=d[1]==0x11;
            Ds4Input in=translate(p->input,p->armed&&!p->suspended?p->previous_extra:rest_extras());
            len=ds4_make_input(&st,&in,0,r);
        }
    }else len=ds4_handle_control(&p->proto,d,n,r);
    if(type==4 && (d[0]&8) && n>=4 && len>1+(int)le(d+2))len=1+le(d+2);
    if(len>p->ch[channel].mtu){r[0]=4;len=1;}
    if(len>0)sendbuf(p,ctx,send,p->ch[channel].peer,r,len);
}
bool receive(Pad *p, void *ctx, Send send, u16 cid, const u8 *d, int n) {
    if (!claim(p, cid, d, n))
        return false;
    if (cid == 1)
        signal_rx(p, ctx, send, d, n);
    else if (up(&p->ch[cid - BASE])) {
        if (cid == BASE) {
            p->queries++;
            int k = sdp(p, d, n, p->ch[0].mtu);
            if (k > 0)
                sendbuf(p, ctx, send, p->ch[0].peer, p->response, k);
        } else if(p->ds)ds_control(p,ctx,send,cid-BASE,d,n);
        else if (cid == BASE + 1)
            control(p, ctx, send, d, n);
    }
    return true;
}
