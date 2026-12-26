// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pad.h"
// Store only the opaque address words returned by SceBt, not pairing keys.
// A profile change deliberately requires a fresh selection.
typedef struct {u32 a,b,profile;} PC;
static inline bool valid_pc(PC pc){
    return pc.profile<=1 && (pc.a||pc.b) && !(pc.a==~0u && pc.b==~0u);
}
static inline bool same_pc(PC x,PC y){
    return x.a==y.a && x.b==y.b && x.profile==y.profile;
}
enum { HOST_LEN=20 };
static inline u32 pc_sum(const u8 *x){
    u32 h=2166136261u;
    for(int i=0;i<16;i++)h=(h^x[i])*16777619u;
    return h;
}
static inline void pc_put(u8 *x,u32 w){
    for(int i=0;i<4;i++)x[i]=(u8)(w>>(8*i));
}
static inline u32 pc_get(const u8 *x){
    return x[0]|((u32)x[1]<<8)|((u32)x[2]<<16)|((u32)x[3]<<24);
}
static inline void encode_pc(u8 *x,PC pc){
    pc_put(x,0x31485043u);pc_put(x+4,pc.a);pc_put(x+8,pc.b);
    pc_put(x+12,pc.profile);pc_put(x+16,pc_sum(x));
}
static inline PC decode_pc(const u8 *x,int n){
    PC nil={0};
    if(n!=HOST_LEN || pc_get(x)!=0x31485043u || pc_sum(x)!=pc_get(x+16))return nil;
    PC pc={pc_get(x+4),pc_get(x+8),pc_get(x+12)};
    return valid_pc(pc)?pc:nil;
}
