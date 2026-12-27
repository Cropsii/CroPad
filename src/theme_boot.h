// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "settings.h"

#define NATIVE_SELF "app0:native.self"
enum { PAF_BOOT_US=6000000, PREVIEW_SECONDS=12 };

// Called only by the Classic launcher, before loading a Bluetooth driver.
// A one-shot trial must leave a bootable preference on disk even if the
// native executable never enters main. Never hide a session recovery screen.
static inline bool try_native(Prefs *prefs,bool recovery,bool force_classic,
                              bool (*save)(Prefs),bool *save_failed) {
    int choice=prefs->item[THEME];
    if(choice==CLASSIC_THEME)return false;
    if(!recovery && !force_classic && choice==VITA_THEME)return true;
    prefs->item[THEME]=CLASSIC_THEME;
    if(!save(*prefs)){
        *save_failed=true;
        return false;
    }
    return !recovery && !force_classic && choice==VITA_PREVIEW;
}

typedef struct { u32 started; bool released; } ThemeTrial;
enum { TRIAL_WAIT, TRIAL_BACK, TRIAL_KEEP };
static inline int trial_step(ThemeTrial *trial,u32 t,bool sampled,u32 buttons,
                             u32 accept,u32 cancel) {
    if(t-trial->started>=PREVIEW_SECONDS*1000000u)return TRIAL_BACK;
    if(!sampled){trial->released=false;return TRIAL_WAIT;}
    if(buttons==cancel)return TRIAL_BACK;
    if(buttons==accept && trial->released)return TRIAL_KEEP;
    trial->released=!buttons;
    return TRIAL_WAIT;
}

// Check for an actual image after PAF starts presenting. Both a clear black
// buffer and an empty single-color page are startup failures. Never probe a
// gameplay frame, where a solid black image can be intentional.
static inline bool frame_has_content(const volatile u32 *base,unsigned width,
        unsigned height,unsigned pitch) {
    if(!base || width!=960 || height!=544 || pitch<width || pitch>2048)return false;
    u32 first=base[0]&0xffffff;
    unsigned different=0;
    for(unsigned y=8;y<height;y+=13)
        for(unsigned x=8;x<width;x+=13)
            if((base[y*pitch+x]&0xffffff)!=first && ++different>=12)return true;
    return false;
}
