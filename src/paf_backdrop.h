// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics.h"
#include "paf_api.h"

// A single half-resolution texture for the firmware's full-screen plane.
// Keep the light on the right, clear of the two text columns.
static float smooth_ramp(float x) {
    return x<=0 ? 0 : x>=1 ? 1 : x*x*(3-2*x);
}
static float glow(float distance) {
    return 1/(1+distance*distance);
}
static void native_backdrop(void) {
    for(int x=0;x<480;x++){
        float t=x/479.0f;
        float crest=50+128*smooth_ramp(t/0.67f)-115*smooth_ramp((t-0.67f)/0.43f);
        float fold=128+29*smooth_ramp(t/0.49f)-103*smooth_ramp((t-0.73f)/0.38f);
        float tail=172+28*smooth_ramp(t/0.62f)-120*smooth_ramp((t-0.57f)/0.59f);
        float edge=0.15f+0.26f*smooth_ramp((t-0.35f)*6)+0.5f*smooth_ramp((t-0.96f)*25);
        float width=15+92*(t-0.55f)*(t-0.55f);
        for(int y=0;y<272;y++){
            float d=y-crest,f=y-fold,k=y-tail;
            float sky=glow((t-0.70f)*2.5f)*glow((y-28)*0.008f);
            float light=edge*(glow(d*0.017f)+0.6f*glow(f*0.035f)+0.28f*glow(k*0.07f));
            float silk=edge*(smooth_ramp(0.5f-d)*glow(d/width)
                            +0.74f*smooth_ramp(0.5f-f)*glow(f*0.11f)
                            +0.45f*smooth_ramp(k+0.5f)*glow(k*0.08f));
            float rim=edge*(glow(d*1.4f)+0.62f*glow(f*1.8f)+0.3f*glow(k*2));
            int r=4+3*sky+2*light+9*silk+86*rim;
            int g=14+31*sky+23*light+47*silk+68*rim;
            int b=38+73*sky+68*light+41*silk+37*rim;
            screen[y][x]=0xff000000u|r|((g<255 ? g : 255)<<8)|((b<255 ? b : 255)<<16);
        }
    }
    native_image(W_wave,480,272,screen[0]);
}
