// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pad.h"

// Bits 14/15 of the private POLL word used to be spare. They never reach
// the HID report, the hat or the generation tag. Zero cancels pending taps.
enum { POLL_IDLE, POLL_FAST, POLL_NORMAL, POLL_ECO };
static inline u32 with_rate(u32 word, unsigned rate) {
    return (word & ~0xc000u) | ((rate & 3u) << 14);
}
static inline unsigned poll_rate(u32 word) { return (word >> 14) & 3u; }
static inline u32 interval_us(unsigned rate) {
    return rate == POLL_FAST ? 2000u : (rate == POLL_ECO ? 8000u : 4000u);
}

// A press and release between two HID service passes would otherwise
// disappear. Save one real digital state, never combine unrelated presses.
// Discard an old edge after a stall. Sticks always use the latest sample.
typedef struct {
    u32 snapshot, rising, at;
} Tap;
static inline void capture_tap(Tap *tap, u32 before, u32 after, u32 t) {
    if (tap->rising && t - tap->at <= 12000u) return;
    u32 press = (after & ~before) & 0xfffu;
    if ((after >> 16) < 8 && (before >> 16) == 8) press |= 0x10000u;
    *tap = (Tap){after, press, t};
}
static inline u32 consume_tap(Tap *tap, u32 latest, u32 t) {
    // A worker can sample its clock before a concurrent POLL gets the lock.
    bool recent = t - tap->at <= 12000u || tap->at - t < 2000u;
    bool lost = (tap->rising & ~latest & 0xfffu) ||
                ((tap->rising & 0x10000u) && (latest >> 16) == 8);
    u32 result = recent && lost ? tap->snapshot : latest;
    tap->rising = 0;
    return result;
}

// Spend only the remainder of this service period asleep. On overload
// yield for a bounded time instead of spinning or issuing a catch-up burst.
static inline u32 worker_delay(u32 period, u32 elapsed) {
    return elapsed < period - 500u ? period - elapsed : 500u;
}
