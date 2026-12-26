// SPDX-License-Identifier: GPL-3.0-or-later
#include <string.h>
#include <assert.h>
#include "pad.h"
typedef struct {
    int id;
    u32 mac0, mac1;
} SceBtEvent;
typedef int tai_hook_ref_t;
typedef int SceUID;
static u32 clock_us=5000;
static int address, from_app = 1, available = 1;
static SceBtEvent next_ev;
static int fallback;
#define TAI_CONTINUE(type, ref, c, f, n) (++fallback)
static int ksceBtReadEvent(SceBtEvent *v, int n) {
    *v = next_ev;
    next_ev.id = 0;
    return !!v->id;
}
static int ksceKernelGetProcessId(void) { return 1; }
static int ksceKernelGetProcessTitleId(int pid, char *t, int len) {
    if (from_app)
        strcpy(t, TITLEID);
    return 0;
}
static u32 ksceKernelGetSystemTimeLow(void) { return clock_us; }

static int inquiry_calls, inquiry_result;
static int ksceBtSetInquiryScan(int enable_scan){
    assert(!enable_scan); ++inquiry_calls; return inquiry_result;
}
static unsigned dial_calls, last_a,last_b;
static int page_result;
static int disconnect_calls,disconnect_rc,bt_locked;
static int ksceBtStartDisconnect(unsigned int a,unsigned int b){
    assert(!bt_locked && a==123 && b==0x45);
    ++disconnect_calls;
    return disconnect_rc;
}
static int ksceBtStartConnect(unsigned int a,unsigned int b){
    last_a=a;last_b=b;dial_calls++;return page_result;
}
