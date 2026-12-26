// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "rate.h"

// All short intervals use unsigned differences so a low-word time wrap
// (~72 minutes) does not stop sampling. No busy waits or catch-up loops.
typedef struct {
    u32 next, period, overruns;
} Pace;
static inline u32 sleep_until_next(Pace *p, u32 start, u32 end, u32 period) {
    u32 base = p->next;
    if (p->period != period || start - base > period/2) base = start;
    p->period = period;
    p->next = base + period;
    if ((int32_t)(p->next - end) < 200 || end - start >= period) {
        ++p->overruns;
        p->next = end + 200;
    }
    return p->next - end;
}

typedef struct {
    u32 reads, fresh, sent;
    bool valid, stamps;
} Rates;
typedef struct {
    bool active, stamps;
    uint64_t stamp;
    u32 start, previous, reads, fresh, baseline, worst;
    Rates last;
} Meter;
static inline u32 per_second(u32 count, u32 elapsed) {
    return (u32)(((uint64_t)count * 1000000u + elapsed/2) / elapsed);
}
static inline bool need_tx(const Meter *m,u32 t) {
    return !m->active || t - m->start >= 1000000u;
}
// Count successful peeks, distinct controller timestamps, and accepted HID
// writes independently. A missing TX counter invalidates no valid reading.
static inline Rates measure(Meter *m, bool playing, u32 t, uint64_t stamp, int tx) {
    if (!playing) {
        m->active = false;
        return (Rates){0};
    }
    if (!m->active) {
        if (tx < 0) return (Rates){0};
        m->active = true;
        m->start = m->previous = t;
        m->stamp = stamp;
        m->stamps = stamp != 0;
        m->reads = m->fresh = 0;
        m->baseline = (u32)tx;
        return (Rates){0};
    }
    if (t - m->previous > m->worst) m->worst = t - m->previous;
    m->previous = t;
    ++m->reads;
    if (stamp != m->stamp) ++m->fresh;
    m->stamps |= stamp != 0;
    m->stamp = stamp;
    u32 elapsed = t - m->start;
    if (elapsed < 1000000u || tx < 0) return (Rates){0};
    if ((u32)tx < m->baseline) {
        m->active = false;
        return (Rates){0};
    }
    m->last = (Rates){per_second(m->reads,elapsed), per_second(m->fresh,elapsed),
                      per_second((u32)tx - m->baseline,elapsed), true, m->stamps};
    m->start = t;
    m->reads = m->fresh = 0;
    m->baseline = (u32)tx;
    m->stamps = stamp != 0;
    return m->last;
}
