// SPDX-License-Identifier: GPL-3.0-or-later
#include "sampling.h"
#include "settings.h"
#include "theme_boot.h"
#include <assert.h>
#include <stdio.h>
static bool save_classic(Prefs p){return p.item[THEME]==CLASSIC_THEME;}
static void test_theme_boot(void){
    Prefs p=defaults;
    bool error=false;
    assert(!try_native(&p,false,false,save_classic,&error));
    advance(&p,THEME,1);
    assert(try_native(&p,false,false,save_classic,&error));
    assert(!error && p.item[THEME]==CLASSIC_THEME);
    p.item[THEME]=VITA_THEME;
    assert(!try_native(&p,false,true,save_classic,&error));
    assert(p.item[THEME]==CLASSIC_THEME);
    ThemeTrial t={0};
    assert(trial_step(&t,0,true,1,1,2)==TRIAL_WAIT);
    assert(trial_step(&t,1,true,0,1,2)==TRIAL_WAIT);
    assert(trial_step(&t,2,true,1,1,2)==TRIAL_KEEP);
    assert(trial_step(&t,12000000,true,0,1,2)==TRIAL_BACK);
    static u32 pixels[544*960];
    assert(!frame_has_content(pixels,960,544,960));
    for(unsigned i=0;i<544*960;i++)pixels[i]=i;
    assert(frame_has_content(pixels,960,544,960));
    puts("OK Classic boot, one-shot PAF preview, L bypass, timeout and black frame rejection");
}
int main(void){
    test_theme_boot();
    Prefs p=defaults;
    u8 old[12]={'C','P','D','1',3,2,1,0,4,3,1,0};
    old[11]=cfg_check(old,11);
    assert(unpack_prefs(&p,old,12)&&!memcmp(p.item,old+4,7)&&p.item[RATE]==0);
    assert(p.item[LANGUAGE]==RUSSIAN && p.wave==WAVE_BLUE);
    for(int i=0;i<12;i++){
        old[i]^=1;assert(!unpack_prefs(&p,old,12));old[i]^=1;
    }
    u8 prior[13]={'C','P','D','2',1,3,2,0,2,3,1,2,0};
    prior[12]=cfg_check(prior,12);
    assert(unpack_prefs(&p,prior,13)&&!memcmp(p.item,prior+4,8)&&!p.ds&&!p.gyro);
    assert(p.item[LANGUAGE]==RUSSIAN && p.wave==WAVE_BLUE);
    u8 ds4[15]={'C','P','D','3',3,2,1,0,1,2,1,2,1,1,0};
    ds4[14]=cfg_check(ds4,14);
    assert(unpack_prefs(&p,ds4,15)&&!memcmp(p.item,ds4+4,8)&&p.ds&&p.gyro);
    assert(p.item[LANGUAGE]==RUSSIAN && p.wave==WAVE_BLUE);
    ds4[13]=2;ds4[14]=cfg_check(ds4,14);
    assert(!unpack_prefs(&p,ds4,15));

    u8 cpd4[16]={'C','P','D','4',1,3,2,0,2,3,1,2,RUSSIAN,1,1,0};
    cpd4[15]=cfg_check(cpd4,15);
    assert(unpack_prefs(&p,cpd4,16) && p.ds && p.gyro && p.wave==WAVE_BLUE);
    assert(p.item[THEME]==CLASSIC_THEME && p.item[LANGUAGE]==RUSSIAN && !memcmp(p.item,cpd4+4,8));
    cpd4[12]=ENGLISH;cpd4[15]=cfg_check(cpd4,15);
    assert(unpack_prefs(&p,cpd4,16) && p.item[LANGUAGE]==ENGLISH && p.item[THEME]==CLASSIC_THEME);
    u8 old_theme[17]={'C','P','D','5',1,3,2,0,2,3,1,2,VITA_THEME,ENGLISH,1,1,0};
    old_theme[16]=cfg_check(old_theme,16);
    Prefs migrated;
    assert(unpack_prefs(&migrated,old_theme,sizeof old_theme));
    assert(!memcmp(&p,&migrated,sizeof p));
    old_theme[3]='6';
    for(unsigned i=0;i<3;i++){
        p.item[THEME]=i;
        p.item[RATE]=i;
        old_theme[4+THEME]=i;
        old_theme[4+RATE]=i;
        old_theme[16]=cfg_check(old_theme,16);
        assert(unpack_prefs(&migrated,old_theme,sizeof old_theme));
        assert(!memcmp(&p,&migrated,sizeof p) && migrated.wave==WAVE_BLUE);
        Prefs decoded=defaults;
        u8 buf[CFG_SIZE];
        pack_prefs(buf,p);
        assert(unpack_prefs(&decoded,buf,CFG_SIZE)&&!memcmp(&decoded,&p,sizeof p));
        assert(!unpack_prefs(&decoded,buf,CFG_SIZE-1));
        buf[4+LANGUAGE]=2;buf[CFG_SIZE-1]=cfg_check(buf,CFG_SIZE-1);
        assert(!unpack_prefs(&decoded,buf,CFG_SIZE));
        pack_prefs(buf,p);
        buf[4+RATE]=3;buf[CFG_SIZE-1]=cfg_check(buf,CFG_SIZE-1);
        assert(!unpack_prefs(&decoded,buf,CFG_SIZE));
    }
    for(u32 gen=0;gen<=GENERATION_MASK;gen++){
        for(u32 i=0;i<=3;i++){
            u32 w=with_rate(poll_word(0x00080fffu,gen),i);
            assert(poll_generation(w)==gen && poll_rate(w)==i && (w&0xf0fffu)==0x80fffu);
        }
    }
    puts("OK CPD1-6 migration, confirmed Vita theme retained from CPD6, CPD7 round trips, rate / generation tags");
    Meter m={0};
    Pace p1={0};
    u32 start=0xfffe0000u,x=start;
    for(u32 i=0;i<=500;++i){
        Rates v=measure(&m,true,x,i/4+1,need_tx(&m,x)?100+(int)i/5:-1);
        if(i==500)assert(v.valid && v.reads==500 && v.stamps && v.fresh==125 && v.sent==100);
        else assert(!v.valid);
        u32 work=150+(i%200);
        x+=work+sleep_until_next(&p1,x,x+work,2000);
    }
    assert(x-start==1002000u && !p1.overruns && m.worst==2000u);
    assert(!measure(&m,false,x,0,-1).valid && !m.active);
    assert(!measure(&m,true,x,0,100).valid);
    assert(!measure(&m,true,x+1000000,0,-11).valid);
    assert(!measure(&m,true,x+1002000,0,5).valid && !m.active);
    assert(sleep_until_next(&p1,x,x+5000,2000)==200 && p1.overruns==1);
    assert(worker_delay(2000,100)==1900 && worker_delay(2000,9000)==500);
    puts("OK rates separated, timer wrap, service cost, missed deadline, inactive and unavailable counters");
    const u32 neutral_bits=8u<<16;
    Tap tap={0};
    for(u32 bit=1;bit<4096;bit*=2){
        capture_tap(&tap,neutral_bits,neutral_bits|bit,0xfffffff0u);
        capture_tap(&tap,neutral_bits|bit,neutral_bits,12);
        assert(consume_tap(&tap,neutral_bits,2000)==(neutral_bits|bit));
        assert(consume_tap(&tap,neutral_bits,4000)==neutral_bits);
    }
    capture_tap(&tap,neutral_bits,0,100);
    assert(consume_tap(&tap,neutral_bits,8100)==0);
    capture_tap(&tap,neutral_bits,0,100);
    assert(consume_tap(&tap,2u<<16,8100)==(2u<<16));
    capture_tap(&tap,neutral_bits,1,0);
    assert(consume_tap(&tap,neutral_bits,12001)==neutral_bits);
    puts("OK brief presses on twelve buttons and hat, no stale edge or artificial direction");
}
