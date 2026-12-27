#include "settings.h"
#include <assert.h>
#include <stdio.h>
static void test_wave_settings(void){
    assert(defaults.wave==WAVE_BLUE);
    for(int i=0;i<256;i++){
        Prefs p=defaults,q=defaults;
        p.ds=p.gyro=1;
        p.wave=i;
        u8 buf[CFG_SIZE];
        pack_prefs(buf,p);
        assert(sizeof buf==18 && !memcmp(buf,"CPD7",4) && buf[16]==i);
        bool valid=i<WAVE_COLORS || (i>=WAVE_STILL && i<WAVE_STILL+WAVE_COLORS);
        assert(unpack_prefs(&q,buf,sizeof buf)==valid);
        assert(!memcmp(&q,valid ? &p : &defaults,sizeof q));
    }
    puts("OK CPD7 all 12 colors in motion and still, invalid wave bytes rejected");
}
int main(void){
    test_wave_settings();
    for(int i=0;i<256;i++){
        assert(adjust(i,12)==axis(i));
        for(int j=0;j<5;j++){
            int d=deadzones[j];
            if(i)assert(adjust(i,d)>=adjust(i-1,d));
            if(i>=128-d&&i<=128+d)assert(adjust(i,d)==128);
            assert(adjust(0,d)==0&&adjust(255,d)==255);
        }
    }
    for(int i=0;i<256;i++){
        Prefs p=defaults,q=defaults;
        int r=0,f=0;
        for(int j=0;j<4;j++){
            int mode=p.item[j]=(i>>(2*j))&3;
            if(mode==0||mode==2)r|=masks[j];
            if(mode==1||mode==2)f|=masks[j];
        }
        assert(touches(p,0xcc0,0)==(unsigned)r);
        assert(touches(p,0,0xcc0)==(unsigned)f);
        assert(touches(p,0xcc0,0xcc0)==(unsigned)(r|f));
        u8 buf[CFG_SIZE]; pack_prefs(buf,p);
        assert(unpack_prefs(&q,buf,sizeof buf)&&!memcmp(&q,&p,sizeof q));
        assert(!unpack_prefs(&q,buf,11));
        for(int j=0;j<CFG_SIZE;j++){
            buf[j]^=1; assert(!unpack_prefs(&q,buf,sizeof buf));buf[j]^=1;
        }
    }
    Prefs p=defaults;
    for(int i=0;i<NROWS;i++){advance(&p,i,-1);advance(&p,i,1);}
    assert(!memcmp(&p,&defaults,sizeof p));
    DisplayMode d={0};u32 t=0xffff0000u;
    assert(center_hit(960,544)&&!center_hit(100,100));
    assert(!display_step(&d,p,true,true,false,t));
    assert(display_step(&d,p,true,true,false,t+550000)&&d.dark);
    assert(!display_step(&d,p,true,true,false,t+2000000)&&d.dark);
    assert(display_step(&d,p,true,false,true,t+3000000)&&!d.dark);
    p.item[TIMER]=1;
    assert(!display_step(&d,p,true,false,false,t+17999999));
    assert(display_step(&d,p,true,false,false,t+18000000)&&d.dark);
    assert(display_step(&d,p,false,false,false,t+19000000)&&!d.dark);
    puts("OK 256 layouts, settings integrity, axes, manual blank, auto blank, wake and clock wrap");
    Shortcut shortcut={0};
    t=0xffffe000u;
    assert(game_keys(&shortcut,1,false,t)==0);
    assert(game_keys(&shortcut,1|0x4000,false,t+39000)==0x4000);
    assert(game_keys(&shortcut,9,true,t+42000)==0);
    assert(game_keys(&shortcut,0,false,t+50000)==0);
    assert(game_keys(&shortcut,8,false,t+100000)==0);
    assert(game_keys(&shortcut,0,false,t+105000)==8);
    assert(game_keys(&shortcut,0,false,t+126000)==0);
    assert(game_keys(&shortcut,1,false,t+130000)==0);
    assert(game_keys(&shortcut,1,false,t+178000)==1);
    assert(game_keys(&shortcut,0,false,t+180000)==0);
    u32 hold=~0u;
    assert(release_sticks(STICKS(0,255,128,128),&hold)==CENTER);
    assert(release_sticks(STICKS(50,50,0,255),&hold)==STICKS(128,128,0,255));
    assert(release_sticks(CENTER,&hold)==CENTER&&!hold);
    for(u32 gen=0;gen<=GENERATION_MASK;gen++){
        u32 word=poll_word(0xffffffffu,gen);
        assert(poll_generation(word)==gen&&(word&0xf0fffu)==0xf0fffu);
    }
    puts("OK separate short/held START and SELECT, staggered chord, independent sticks and all generation tags");
}
