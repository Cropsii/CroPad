// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pad.h"
// Sanity check for the specific 3.65 L2CAP implementation documented by VitaPlay.
// Require at least two of its three adjacent wrappers to reference the expected
// common sender using a short forward Thumb-2 BL/B.W. Never infer substitute
// offsets or try another ABI. This is a necessary check, not a proof of safety.
static int refers_to_sender(const u16 *text, u32 start, u32 end) {
    for (u32 p=start; p+4<=end; p+=2) {
        u32 delta=0x109ecu-p-4;
        u16 a=(u16)(0xf000 | ((delta>>12)&0x3ff));
        u16 b=(u16)(0xb800 | ((delta>>1)&0x7ff));
        if (text[p/2]==a && (text[p/2+1]&0xbfff)==b) return 1;
    }
    return 0;
}
static int layout365(const u16 *text, u32 size) {
    if (!text || ((uintptr_t)text&1) || size<0x1bfe4) return 0;
    return refers_to_sender(text,0x6422,0x646e)+refers_to_sender(text,0x646e,0x64b8)+
           refers_to_sender(text,0x64b8,0x6500)>=2;
}
