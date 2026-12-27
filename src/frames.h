// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdatomic.h>

// One producer, one consumer. The lock protects only the snapshot copy.
// The polling thread may replace an obsolete frame or skip a busy slot.
// All display requests and writes to VRAM are owned by the consumer.
typedef struct { UI ui; bool dark; } Scene;
typedef struct {
    atomic_flag lock;
    atomic_bool stop;
    bool pending;
    Scene slot;
} Mailbox;
static Mailbox frames = { .lock = ATOMIC_FLAG_INIT };
static bool submit_frame(const UI *ui, bool dark) {
    if (atomic_flag_test_and_set_explicit(&frames.lock, memory_order_acquire)) return false;
    frames.slot = (Scene){*ui, dark};
    frames.pending = true;
    atomic_flag_clear_explicit(&frames.lock, memory_order_release);
    return true;
}
static bool receive_frame(Scene *out) {
    if (atomic_flag_test_and_set_explicit(&frames.lock, memory_order_acquire)) return false;
    bool ready = frames.pending;
    if (ready) {
        *out = frames.slot;
        frames.pending = false;
    }
    atomic_flag_clear_explicit(&frames.lock, memory_order_release);
    return ready;
}
