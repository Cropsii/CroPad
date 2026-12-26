// SPDX-License-Identifier: GPL-3.0-or-later
#include "pad.h"
#ifdef __vita_kernel__
#include <psp2kern/kernel/sysclib.h>
#else
#include <string.h>
#endif
#include "record.inc"
static int be(const u8 *p) { return 256 * p[0] + p[1]; }
static void put(u8 *p, unsigned v) {
    p[0] = v >> 8;
    p[1] = v;
}
static int sequence(const u8 **p, const u8 *end) {
    const u8 *s = *p;
    if (end - s < 2)
        return -1;
    int h = s[0] == 53 ? 2 : s[0] == 54 ? 3 : 0;
    if (!h || end - s < h)
        return -1;
    int n = h == 2 ? s[1] : be(s + 1);
    if (n > end - s - h)
        return -1;
    *p = s + h;
    return n;
}
static int match(const u8 *s, int n) {
    const u8 *end = s + n;
    int good = 3, count = 0;
    static const u8 base[] = {0, 0, 16, 0, 128, 0, 0, 128, 95, 155, 52, 251};
    while (s < end) {
        if (++count > 12)
            return -1;
        int w = *s == 0x19 ? 2 : *s == 0x1a ? 4 : *s == 0x1c ? 16 : 0;
        s++;
        if (!w || end - s < w)
            return -1;
        if ((w > 2 && be(s)) || (w == 16 && memcmp(s + 4, base, 12)))
            good = 0;
        int v = be(s + (w == 2 ? 0 : 2));
        if (v == 0x1124 || v == 0x11) good &= 1;
        else if (v == 0x1200 || v == 1) good &= 2;
        else if (v != 0x1002 && v != 0x0100) good = 0;
        s += w;
    }
    return count ? good : -1;
}
static int included(const u8 *s, int n, int id) {
    int found = 0;
    if (!n)
        return -1;
    while (n) {
        if (n >= 3 && *s == 9) {
            if (be(s + 1) == id)
                found = 1;
            s += 3;
            n -= 3;
        } else if (n >= 5 && *s == 10) {
            int a = be(s + 1), b = be(s + 3);
            if (a > b)
                return -1;
            if (a <= id && id <= b)
                found = 1;
            s += 5;
            n -= 5;
        } else
            return -1;
    }
    return found;
}
static int err(u8 *out, int reason) {
    out[0] = 1;
    put(out + 3, 2);
    put(out + 5, reason);
    return 7;
}
// ServiceSearch, ServiceAttribute and ServiceSearchAttribute, with byte-offset continuation tokens.
int sdp(Pad *p, const u8 *q, int n, int mtu) {
    if (n < 5 || mtu < 48)
        return 0;
    u8 *o = p->response, *data = p->attrs;
    const u8 *s = q + 5, *end = q + n;
    int op = q[0], yes = 1;
    o[1] = q[1];
    o[2] = q[2];
    if (be(q + 3) != n - 5)
        return err(o, 4);
    if (op == 2 || op == 6) {
        int len = sequence(&s, end);
        if (len < 0 || (yes = match(s, len)) < 0)
            return err(o, 3);
        if (!p->ds) yes &= 1;
        s += len;
    } else if (op == 4) {
        if (end - s < 4)
            return err(o, 3);
        yes = be(s + 2);
        if (be(s) != 1 || (yes != 1 && !(p->ds && yes == 2)))
            return err(o, 2);
        s += 4;
    } else
        return err(o, 3);
    if (end - s < 3)
        return err(o, 3);
    int limit = be(s);
    s += 2;
    if (op == 2) {
        if (!limit || end - s != 1 || *s)
            return err(o, 3);
        o[0] = 3;
        int total = !!(yes & 1) + !!(yes & 2);
        if (total > limit) total = limit;
        put(o + 3, 5 + 4 * total);
        put(o + 5, total);
        put(o + 7, total);
        int j = 0;
        for (int id=1; id<=2 && j<total; id++) if (yes & id) {
            put(o + 9 + j*4, 1);
            put(o + 11 + j*4, id);
            j++;
        }
        o[9 + 4 * total] = 0;
        if (yes & 1) p->queried = true;
        return 10 + 4 * total;
    }
    if (limit < 7)
        return err(o, 3);
    int len = sequence(&s, end);
    if (len < 0 || included(s, len, 0) < 0)
        return err(o, 3);
    const u8 *ids = s;
    s += len;
    int offset = 0;
    if (end - s == 3 && *s == 2)
        offset = be(s + 1);
    else if (end - s != 1 || *s)
        return err(o, 5);
    int pos = 3;
    for (int id=1; id<=2; id++) {
        if (!(yes & id)) continue;
        const Attribute *table = id==2 ? device_id : p->ds ? ds_records : records;
        unsigned count = (id==2 ? sizeof device_id : p->ds ? sizeof ds_records :
                          sizeof records) / sizeof *table;
        int header=pos;
        if (op==6) pos+=3;
        for (unsigned i=0; i<count; i++) {
            if (!included(ids,len,table[i].id)) continue;
            if (pos+table[i].len>(int)sizeof p->attrs) return err(o,6);
            memcpy(data+pos,table[i].ptr,table[i].len);
            pos+=table[i].len;
        }
        if (id==1) p->queried=true;
        if (op==6) {
            if (pos==header+3) pos=header;
            else {data[header]=54;put(data+header+1,pos-header-3);}
        }
    }
    data[0] = 54;
    put(data + 1, pos - 3);
    if (offset >= pos)
        return err(o, 5);
    int take = pos - offset;
    if (take > limit)
        take = limit;
    if (take > mtu - 10)
        take = mtu - 10;
    o[0] = op + 1;
    put(o + 5, take);
    memcpy(o + 7, data + offset, take);
    int rem = offset + take < pos;
    o[7 + take] = rem ? 2 : 0;
    if (rem)
        put(o + 8 + take, offset + take);
    put(o + 3, take + 3 + 2 * rem);
    return take + 8 + 2 * rem;
}
