// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "ds_extra.h"
#define TITLEID "CRPD00365"
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
enum { POLL = 1, OPEN, ARM, END, REPORTS, LASTERR, SCANRC, COUNTS, BT_NID, PEER, IDLE, ABI, INIT_RUN, INIT_RESULT, INIT_DETAIL, ROUTE, FIRST_PSM, REMAINING, RETURNS,
       TARGET, SAVED_STATE, ADDR_LO, ADDR_HI, ADDR2_LO, ADDR2_HI, DIAL_STATUS, DIAL_CODE, RESUME_PC, TX_BUSY_COUNT, TX_RECOVERED, CHANNEL_RETRIES };
enum { PC_DISCONNECT=DS_STATUS+1, MEDIA_REFUSALS };
enum { END_CHANNELS, END_PC, END_RECONNECT };
enum { D_IDLE, D_START, D_ACL, D_ECHO, D_CTRL, D_INTR, D_READY, D_FAILED, D_HOST, D_RETRY };
enum { DIAL_SEC=22 };
enum {
    DISC = 1,
    SDP = 2,
    CONTROL = 4,
    INTERRUPT = 8,
    LINK = 16,
    LIVE = 32,
    PAUSED = 64,
    EXPIRED = 128, STARTING = 256, GOT_EVENT = 512, GOT_REQUEST = 1024,
    RETURNING = 2048, TX_LOST = 4096, UNPLUGGED = 8192,
    FLAG_MASK = 0x3fff, GENERATION_SHIFT = 14, GENERATION_MASK = 0x3fff,
    POLL_BUSY = 0x20000000
};
enum { SEARCH_SEC=90, RETURN_SEC=60 };
// Spare bits in the app-only button word tag the sampled HID connection.
// Only the original 12 buttons and the hat reach the HID report.
static inline u32 poll_word(u32 bits,u32 gen) {
    return (bits & 0xf0fffu) | ((gen & 0xfffu)<<20) | (gen&0x3000u);
}
static inline u32 poll_generation(u32 word) {
    return (word>>20)|(word&0x3000u);
}
#define CENTER 0x80808080u
#define STICKS(a, b, c, d) ((u32)(a) | ((u32)(b) << 8) | ((u32)(c) << 16) | ((u32)(d) << 24))
typedef struct {
    u8 v[9];
} Packet;
static inline u8 axis(int x) {
    int v = x - 128, m = v < 0 ? -v : v;
    if (m <= 12)
        return 128;
    int max = v < 0 ? 128 : 127;
    int out = ((m - 12) * max + (max - 12) / 2) / (max - 12);
    return v < 0 ? 128 - out : 128 + out;
}
static inline u32 axes(int x, int y, int z, int r) {
    return STICKS(axis(x), axis(y), axis(z), axis(r));
}
// Upper touch corners for triggers, lower corners for stick clicks. Ignore resting fingers in the
// middle.
static inline unsigned touch_zone(int x, int y, int top, int bottom) {
    if (x < 0 || x > 1919 || y < top || y > bottom || bottom <= top || (x >= 640 && x < 1280))
        return 0;
    int v = 100 * (y - top) / (bottom - top);
    if (v > 35 && v < 65)
        return 0;
    return 1u << ((v <= 35 ? 6 : 10) + (x >= 1280));
}
static inline u32 buttons(u32 b, u32 touch) {
    const unsigned int map[] = {0x4000, 0x2000, 0x8000, 0x1000, 0x100, 0x200, 0, 0, 1, 8};
    u32 bits = touch & 0xcc0;
    for (unsigned i = 0; i < 10; i++)
        if (b & map[i])
            bits |= 1u << i;
    int dy = !!(b & 0x40) - !!(b & 0x10), dx = !!(b & 0x20) - !!(b & 0x80);
    static const u8 hats[] = {7, 0, 1, 6, 8, 2, 5, 4, 3};
    return bits | ((u32)hats[4 + dy * 3 + dx] << 16);
}
static inline Packet packet(u32 b, u32 a) {
    return (Packet){{0xa1, 1, b & 255, (b >> 8) & 15, (b >> 16) & 15, a & 255, (a >> 8) & 255,
                     (a >> 16) & 255, a >> 24}};
}
static inline Packet neutral(void) { return packet(8u << 16, CENTER); }
typedef struct {
    u16 peer, mtu, refused;
    u8 id, in, out, requested;
} Channel;
typedef struct {
    Channel ch[3];
    bool armed, suspended, queried, unplugged;
    u8 next_id, idle;
    Packet input;
    bool ds;
    Ds4State proto;
    Extras extra, previous_extra;
    u32 delta_us;
    bool was_extended;
    u32 sent, queries, errors, accepted;
    int last;
    u8 attrs[512], response[544];
} Pad;
typedef int (*Send)(void *ctx, u16 cid, const u8 *buf, int n);
extern const u8 hid_desc[];
extern const int hid_len;
void reset(Pad *);
int state(const Pad *);
bool claim(const Pad *, u16 cid, const u8 *d, int n);
bool receive(Pad *, void *, Send, u16 cid, const u8 *d, int n);
int request_hid(Pad *,void *,Send,int);
int report(Pad *, void *, Send, Packet);
int sdp(Pad *, const u8 *, int, int);
