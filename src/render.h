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
static bool screen_dark;
static void render_once(void) {
    Scene scene;
    if (!receive_frame(&scene)) return;
    if (scene.dark != screen_dark) {
        set_display(scene.dark, scene.ui.prefs.item[BLACK]);
        screen_dark = scene.dark;
    }
    if (!screen_dark) present(&scene.ui);
}
static void restore_screen(void) {
    if (screen_dark) set_display(false,false);
    screen_dark = false;
}
static SceUID painter = -1;
#ifndef APP_SIM
static int render_loop(SceSize size, void *arg) {
    (void)size; (void)arg;
    while (!atomic_load_explicit(&frames.stop, memory_order_acquire)) {
        render_once();
        sceKernelDelayThread(screen_dark ? 16000 : 4000);
    }
    restore_screen();
    return 0;
}
static int start_painter(void) {
    SceUID tid = sceKernelCreateThread("CroPadDisplay",render_loop,0x10000110,0x10000,0,0,NULL);
    if (tid < 0) return tid;
    int rc = sceKernelStartThread(tid,0,NULL);
    if (rc < 0) sceKernelDeleteThread(tid);
    else painter = tid;
    return rc;
}
static bool stop_painter(void) {
    if (painter < 0) { restore_screen(); return true; }
    atomic_store_explicit(&frames.stop,true,memory_order_release);
    if (sceKernelWaitThreadEnd(painter,NULL,NULL) < 0) return false;
    sceKernelDeleteThread(painter);
    painter = -1;
    return true;
}
#else
static int start_painter(void) { return 0; }
static bool stop_painter(void) { restore_screen(); return true; }
#endif
static bool publish(const UI *ui, bool dark) {
    if (!submit_frame(ui, dark)) return false;
    if (painter < 0) render_once();
    return true;
}
