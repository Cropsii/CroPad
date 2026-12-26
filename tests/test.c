// SPDX-License-Identifier: GPL-3.0-or-later
#include "pad.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static u8 sent[544];
static int len, channel, txs;
static int tx(void *ctx, u16 cid, const u8 *d, int n) {
    (void)ctx;
    assert(cid && n > 0 && n <= 544);
    memcpy(sent, d, n);
    len = n;
    channel = cid;
    txs++;
    return 0;
}
static int fail(void *ctx, u16 cid, const u8 *d, int n) {
    (void)ctx;
    (void)cid;
    (void)d;
    (void)n;
    return -44;
}
static Pad p;
static int get(const u8 *d) { return d[0] * 256 + d[1]; }
static void opench(int i, int psm) {
    int cid = 0x44 + i;
    u8 req[] = {2, 2, 4, 0, psm, 0, cid, 0};
    assert(receive(&p, NULL, tx, 1, req, 8));
    assert(channel == 1 && sent[0] == 4 && sent[4] == cid);
    u8 ack[] = {5, sent[1], 6, 0, 0x78 + i, 0, 0, 0, 0, 0};
    u8 conf[] = {4, 4, 8, 0, 0x78 + i, 0, 0, 0, 1, 2, 0xa0, 2};
    assert(receive(&p, NULL, tx, 1, ack, 10));
    assert(receive(&p, NULL, tx, 1, conf, 12));
    assert(sent[0] == 5 && sent[4] == cid && !sent[8]);
}
static void descriptor(void) {
    opench(0, 1);
    u8 search[] = {2, 0, 13, 0, 8, 53, 3, 25, 17, 36, 0, 10, 0};
    assert(receive(&p, NULL, tx, 0x78, search, sizeof search));
    assert(sent[0] == 3 && get(sent + 5) == 1 && len == 14 && channel == 0x44);
    search[9] = 42;
    assert(receive(&p, NULL, tx, 0x78, search, sizeof search));
    assert(sent[0] == 3 && !get(sent + 5) && len == 10);
    u8 attr[] = {4, 0, 2, 0, 10, 0, 1, 0, 1, 2, 0, 53, 3, 9, 2, 6, 0};
    // Correct parameter length for handle, max count, list, token.
    attr[4] = sizeof attr - 5;
    assert(receive(&p, NULL, tx, 0x78, attr, sizeof attr));
    assert(sent[0] == 5 && sent[10] == 9 && get(sent + 11) == 0x206 && len == 8 + 14 + hid_len);
    assert(!memcmp(sent + 21, hid_desc, hid_len));
    u8 q[] = {6, 1, 25, 0, 15, 53, 3, 25, 17, 36, 2, 0, 53, 5, 10, 0, 0, 255, 255, 0, 0, 0};
    assert(receive(&p, NULL, tx, 0x78, q, 20));
    assert(sent[0] == 7 && len > 215 && sent[len - 1] == 0 && get(sent + 5) == len - 8);
    int expected = len - 8;
    u8 full[544];
    memcpy(full, sent + 7, expected);
    int offset = 0;
    p.ch[0].mtu = 48;
    q[10] = 0;
    q[11] = 33;
    for (int k = 0; k < 40; k++) {
        assert(receive(&p, NULL, tx, 0x78, q, 5 + q[4]));
        int part = get(sent + 5);
        assert(part <= 33 && part > 0 && len <= 48 && offset + part <= expected);
        assert(!memcmp(sent + 7, full + offset, part));
        offset += part;
        if (!sent[7 + part])
            break;
        assert(sent[7 + part] == 2 && get(sent + 8 + part) == offset);
        memcpy(q + 19, sent + 7 + part, 3);
        q[4] = 17;
    }
    assert(offset == expected);
    q[20] = 255;
    assert(receive(&p, NULL, tx, 0x78, q, 22));
    assert(sent[0] == 1 && get(sent + 5) == 5);
    u8 close[] = {6, 10, 4, 0, 0x78, 0, 0x44, 0};
    assert(receive(&p, NULL, tx, 1, close, sizeof close) && !p.ch[0].peer);
    puts("OK SDP: search, attribute lookup, 48-byte MTU, continuation, close");
}
static void inputs(void) {
    assert(buttons(0, 0) == 0x80000 && buttons(0xffff, 0xcc0) == 0x80fff);
    u32 d[] = {16, 48, 32, 96, 64, 192, 128, 144, 0};
    for (int i = 0; i < 9; i++)
        assert((buttons(d[i], 0) >> 16) == (unsigned)i);
    assert(axis(0) == 0 && axis(255) == 255 && axis(116) == 128 && axis(140) == 128);
    for (int i = 1; i < 256; i++)
        assert(axis(i) >= axis(i - 1));
    assert(touch_zone(150, 150, 108, 889) == 64 && touch_zone(1700, 800, 108, 889) == 2048);
    assert(touch_zone(1600, 200, 108, 889) == 128 && touch_zone(400, 792, 108, 889) == 1024);
    assert(!touch_zone(980, 182, 108, 889) && !touch_zone(100, 480, 108, 889));
    assert(axes(128, 128, 128, 128) == CENTER);
    assert(!memcmp(neutral().v, (u8[]){161, 1, 0, 0, 8, 128, 128, 128, 128}, 9));
    puts("OK 12 buttons, 8 directions + neutral, both sticks, four rear zones and dead zones");
}
static void hid(void) {
    u8 other[] = {2, 14, 4, 0, 25, 0, 66, 0};
    assert(!receive(&p, NULL, tx, 1, other, sizeof other));
    opench(1, 17);
    opench(2, 19);
    assert(state(&p) == (SDP | CONTROL | INTERRUPT));
    assert(report(&p, NULL, tx, neutral()) < 0);
    p.armed = true;
    Packet v = packet(buttons(0x4010, 0), STICKS(0, 255, 128, 128));
    assert(!report(&p, NULL, tx, v) && channel == 0x46 && len == 9);
    assert(!memcmp(sent, (u8[]){161, 1, 1, 0, 0, 0, 255, 128, 128}, 9));
    assert(receive(&p, NULL, tx, 0x79, (u8[]){0x41, 1}, 2) && !memcmp(sent, v.v, 9) &&
           channel == 0x45);
    assert(receive(&p, NULL, tx, 0x79, (u8[]){0x60}, 1) && len == 2 && sent[0] == 160 &&
           sent[1] == 1);
    assert(receive(&p, NULL, tx, 0x79, (u8[]){0x13}, 1) && report(&p, NULL, tx, v) < 0);
    assert(receive(&p, NULL, tx, 0x79, (u8[]){0x14}, 1) && !report(&p, NULL, tx, v));
    assert(report(&p, NULL, fail, neutral()) == -44 && p.sent == 2 && p.errors == 1);
    assert(!report(&p, NULL, tx, neutral()) && !memcmp(sent, neutral().v, 9));
    assert(receive(&p, NULL, tx, 1, (u8[]){6, 7, 4, 0, 0x7a, 0, 0x46, 0}, 8));
    assert(!p.armed && report(&p, NULL, tx, v) < 0);
    puts("OK Classic HID: config, consent, get-report, protocol, suspend, resume, TX failure, "
         "neutral and disconnect");
}
int main(void) {
    reset(&p);
    inputs();
    descriptor();
    hid();
    u8 data[672];
    srand(471);
    for (int i = 0; i < 30000; i++) {
        int n = rand() % 673;
        for (int j = 0; j < n; j++)
            data[j] = rand();
        if (n >= 5) {
            data[0] = 2 + 2 * (i % 3);
            data[3] = (n - 5) >> 8;
            data[4] = n - 5;
        }
        int k = sdp(&p, data, n, 48 + rand() % 625);
        assert(k >= 0 && k <= 544);
        receive(&p, NULL, tx, 1, data, n);
    }
    puts("OK 30000 bounded parser cases");
}
