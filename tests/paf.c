#include "paf_recorder.h"
#include "paf_effects.h"
typedef struct {struct {float x,y,z;} accelerometer,gyro;} SceMotionSensorState;
static SceMotionSensorState sample;
static int starts,stops,reads,tilt_error;
static int sceMotionStartSampling(void){starts++;return tilt_error;}
static void sceMotionStopSampling(void){stops++;}
static int sceMotionGetSensorState(SceMotionSensorState *out,int n){
    reads++;
    assert(n==1 && starts>stops);
    *out=sample;
    return tilt_error;
}
#include "paf_tilt.h"

static void test_tilt(void){
    MenuTilt sensor={0};
    Effects e={0};
    u32 t=UINT32_MAX-400;
    sample.accelerometer.x=0.8f;
    tilt_step(&sensor,true,t);
    tilt_step(&sensor,true,t+30000);
    assert(reads==1 && starts==1);
    for(int i=1;i<=30;i++)tilt_step(&sensor,true,t+=34000u);
    u32 left=atomic_load(&reflected);
    assert((left&255)<16);
    glint_frame(&e,left);
    assert(glints_on && !((screen[6][0]|screen[6][95])>>24));
    int peak=0;
    for(int y=0;y<GLINT_H;y++){
        int a=screen[y][left&255]>>24;
        if(a>peak)peak=a;
    }
    assert(peak>120 && peak<=175);
    sample.accelerometer.x=-0.8f;
    for(int i=0;i<30;i++)tilt_step(&sensor,true,t+=34000u);
    u32 right=atomic_load(&reflected);
    assert((right&255)>80);
    fail_image=W_glint_palette;
    glint_frame(&e,right);
    assert(!glints_on);
    glint_frame(&e,right);
    assert(glints_on && e.shine==right);
    sample.accelerometer.x=NAN;
    sample.gyro.y=INFINITY;
    tilt_step(&sensor,true,t+=34000u);
    assert(isfinite(sensor.x));
    tilt_error=-1;
    tilt_step(&sensor,true,t+=34000u);
    glint_frame(&e,atomic_load(&reflected));
    assert(!glints_on);
    tilt_step(&sensor,false,t);
    tilt_step(&sensor,true,t);
    tilt_step(&sensor,true,t+50000u);
    tilt_step(&sensor,false,t);
    assert(starts==2 && stops==1 && !atomic_load(&reflected));
    puts("OK PAF tilt throttle, time wrap, bevel limits, texture retry and sensor failures");
}

static void test_panels(void){
    Effects e={0};
    u32 t=UINT32_MAX-200;
    fold_frame(&e,PAGE_SETTINGS,true,t);
    assert(!e.hinge && !moving_panel);
    fold_frame(&e,PAGE_EDITOR,true,t);
    assert(e.hinge==1 && moving_panel==W_menu && rotation_x>0.5f);
    float last=rotation_x;
    for(unsigned i=1;i<=22;i++){
        fold_frame(&e,PAGE_EDITOR,true,t+i*10000u);
        assert(rotation_x>=0 && rotation_x<last);
        assert(fabsf(panel_y+272*(1-2*rotation_x*rotation_x)-272)<0.001f);
        assert(fabsf(panel_z+544*rotation_x*rotation_w)<0.001f);
        last=rotation_x;
    }
    assert(!e.hinge && opacity==1 && rotation_x==0 && rotation_w==1);
    fold_frame(&e,PAGE_ICONS,true,t);
    assert(moving_panel==W_picker);
    fold_frame(&e,PAGE_EDITOR,true,t+10);
    assert(moving_panel==W_menu && e.hinge==-1 && panel_y<0 && rotation_x<0);
    fold_frame(&e,PAGE_SETTINGS,true,t+20);
    fold_frame(&e,PAGE_COLORS,true,t+30);
    assert(moving_panel==W_colors && e.hinge==1);
    fold_frame(&e,PAGE_COLORS,false,t+40);
    assert(!e.hinge && !rotation_x && !panel_y && !panel_z && opacity==1);
    fold_frame(&e,PAGE_SETTINGS,false,t+50);
    assert(!e.hinge);
    for(int i=PAGE_TEXT;i<=PAGE_DARK;i++){
        fold_frame(&e,PAGE_EDITOR,true,t);
        fold_frame(&e,i,true,t+50000);
        assert(!e.hinge && !rotation_x && opacity==1);
    }
    puts("OK hinged PAF panels, fast reversal, anchored edge, motion off and instant gameplay");
}

static void test_light(void){
    Effects e={0};
    UI u={.prefs=defaults,.st=LIVE,.feedback=0x1ff0000};
    assert(!ds4_light(&u,PAGE_PLAY));
    u.prefs.ds=1;
    assert(!ds4_light(&u,PAGE_DARK) && !ds4_light(&u,PAGE_SETTINGS));
    u.st|=PAUSED;
    assert(!ds4_light(&u,PAGE_PLAY));
    u.st=LIVE;
    u32 t=UINT32_MAX-1;
    rim_frame(&e,ds4_light(&u,PAGE_PLAY),t);
    assert(rim_on && rim_uploads==1 && rim_rgb[0]==1 && !rim_rgb[1] && !rim_rgb[2]);
    assert((screen[0][0]>>24)>150 && !(screen[68][120]>>24));
    for(int i=0;i<30;i++)rim_frame(&e,0xff0000,t+=16667u);
    assert(tint_updates==1);
    rim_frame(&e,0x0000ff,t+=16667u);
    assert(rim_rgb[0]>0 && rim_rgb[2]>0 && !rim_rgb[1]);
    for(int i=0;i<32;i++)rim_frame(&e,0x0000ff,t+=16667u);
    assert(!rim_rgb[0] && rim_rgb[2]==1 && rim_uploads==1);
    rim_frame(&e,0,t);
    assert(!rim_on);
    rim_frame(&e,0x00ff00,t);
    assert(rim_on && rim_rgb[1]==1 && !rim_rgb[2] && rim_uploads==1);
    puts("OK DS4 edge lighting, channel order, blending, mask reuse, pause and dark screen");
}
static void save_wave(const Wave *w) {
    wave_paint(w,WAVE_WIDTH,WAVE_HEIGHT);
    for(int y=0;y<WAVE_HEIGHT;y++)
        assert(fwrite(screen[y],4,WAVE_WIDTH,stdout)==WAVE_WIDTH);
}

static void preview(void) {
    UI u={.prefs=defaults,.a=CENTER,.b=8u<<16};
    Wave w={0};
    for(int frame=0;frame<180;frame++){
        u.a=frame>=35 && frame<64 ? STICKS(212,62,128,128) : CENTER;
        u.wave_x=frame>=88 && frame<130 ? (frame-88)*16+120 : 0;
        u.wave_y=u.wave_x ? 92 : 0;
        u.b=(8u<<16)|(frame==146 ? 1 : 0);
        assert(wave_step(&w,wave_input(&u,PAGE_SETTINGS),frame*WAVE_PERIOD));
        if(!(frame%2))save_wave(&w);
    }
    for(int i=0;i<WAVE_COLORS;i++){
        w=(Wave){0};
        u.prefs.wave=i;
        assert(wave_step(&w,wave_input(&u,PAGE_SETTINGS),0));
        save_wave(&w);
    }
}

static void test_waves(void) {
    UI u={.a=CENTER,.b=8u<<16,.prefs=defaults};
    Wave w={0};
    WaveInput in=wave_input(&u,PAGE_SETTINGS);
    u32 start=UINT32_MAX-400;
    assert(wave_step(&w,in,start));
    assert(!wave_step(&w,in,start+1000u));
    assert(wave_step(&w,in,start+WAVE_PERIOD) && w.phase[0]>0);
    Wave idle=w;
    in.axes=STICKS(255,24,128,128);in.x=220;in.y=30;in.buttons|=1;
    assert(wave_step(&w,in,start+2*WAVE_PERIOD));
    assert(w.pan>0 && w.tilt<0 && w.pressure>0 && w.pulse>0 && w.origin>0);
    assert(wave_step(&idle,wave_input(&u,PAGE_SETTINGS),start+2*WAVE_PERIOD));
    assert(w.phase[0]>idle.phase[0]);
    in.choice=WAVE_STILL|4;
    assert(wave_step(&w,in,start+3*WAVE_PERIOD));
    assert(!wave_step(&w,in,start+8*WAVE_PERIOD));
    float phase=w.phase[0];
    assert(!wave_step(&w,wave_input(&u,PAGE_DARK),0));
    assert(!wave_step(&w,wave_input(&u,PAGE_PLAY),100));
    assert(!wave_step(&w,wave_input(&u,PAGE_TEXT),200));
    assert(wave_step(&w,wave_input(&u,PAGE_EDITOR),90000000u));
    assert(w.phase[0]==phase);
    for(int i=0;i<1800;i++){
        if(!(i%30))wave_paint(&w,WAVE_WIDTH,WAVE_HEIGHT);
        wave_step(&w,wave_input(&u,PAGE_ICONS),90000000u+(i+1)*WAVE_PERIOD);
    }
    puts("OK PAF wave motion, throttle, wrap, gestures, static, game, sleep and resume");
}

static void test_profile_symbols(void){
    UI u={.prefs=defaults,.launch=1,.a=CENTER,.b=8u<<16};
    LabelBank bank=initial_labels;
    bank.slot=1;
    select_game(&u.labels,&bank);
    native_present(&u);
    u32 bolt=symbols_drawn[W_mapIcon0];
    assert(bolt && !symbols_drawn[W_mapIcon4]);
    u.labels.open=true;
    u.labels.swaps=SWAP_L;
    native_present(&u);
    assert(!symbols_drawn[W_mapIcon0] && symbols_drawn[W_mapIcon4]==bolt);
    assert(row_icons[1]==-1 && row_icons[5]==W_mapIcon4);
    assert(!*captions[W_meta] && !*captions[W_palette] && *captions[W_gameMeta]);
    for(int i=0;i<LABEL_BUTTONS;i++)u.labels.game.icon[i]=i+1;
    for(int s=0;s<=SWAP_BOTH;s++){
        u.labels.swaps=s;
        native_present(&u);
        for(int i=0;i<LABEL_BUTTONS;i++){
            assert(row_icons[i+1]==W_mapIcon0+i);
            assert(symbols_drawn[W_mapIcon0+i]);
            assert((symbols_drawn[W_mapIcon0+i]==bolt)==(label_index(i,s)==LABEL_L2));
        }
    }
    // Same captions on another slot must not leave the old icons behind.
    bank.slot=2;select_game(&u.labels,&bank);native_present(&u);
    for(int i=0;i<LABEL_BUTTONS;i++)assert(!symbols_drawn[W_mapIcon0+i] && row_icons[i+1]==-1);
    fail_image=W_mapIcon0;
    bank.slot=1;select_game(&u.labels,&bank);native_present(&u);
    assert(row_icons[1]==-1);
    native_present(&u);
    assert(row_icons[1]==W_mapIcon0 && symbols_drawn[W_mapIcon0]==bolt);
    bank.slot=0;select_game(&u.labels,&bank);u.labels.open=false;
    native_present(&u);
    assert(!symbols_drawn[W_mapIcon0] && *captions[W_meta] && !*captions[W_gameMeta]);
    puts("OK Vita profile icons: Isaac, four layouts, empty slots, upload retry and disabled labels");
}

int main(int argc,char **argv){
    if(argc>1 && !strcmp(argv[1],"--waves")){preview();return 0;}
    record=argc>1;
    if(!record){test_waves();test_profile_symbols();test_tilt();test_panels();test_light();}
    Wave w={0};
    for(int ru=record;ru<2;ru++){
        UI u={.prefs=defaults,.launch=1,.battery=84,.a=CENTER,.b=8u<<16};
        u.prefs.item[LANGUAGE]=ru;
        LabelBank bank=initial_labels;bank.slot=1;select_game(&u.labels,&bank);
#define CHECK(mode) do {if(!record||!strcmp(argv[1],#mode)){native_present(&u);assert(page==PAGE_##mode);if(record)return 0;}}while(0)
        wave_frame(&w,wave_input(&u,PAGE_SETTINGS),0);
        CHECK(SETTINGS);
        if(!record){
            u.prefs.ds=1;CHECK(SETTINGS);
            u.prefs.gyro=1;u.saved=true;CHECK(SETTINGS);
            u.bt_unavailable=true;CHECK(SETTINGS);
            assert(strstr(captions[W_detail],"START") && strstr(captions[W_detail],"Bluetooth"));
            assert(!strcmp(captions[W_footer2],ru ? "Повторить" : "Retry"));
            u.bt_unavailable=false;
            u.menu=true;CHECK(SETTINGS);
            u.menu=u.saved=false;
            u.prefs.ds=u.prefs.gyro=0;
        }
        u.coloring=true;
        for(int i=0;i<WAVE_COLORS;i++){u.draft_color=i;CHECK(COLORS);}
        u.draft_color|=WAVE_STILL;CHECK(COLORS);
        u.coloring=false;
        for(int i=1;i<=PROFILE_ROW;i++){u.row=i;CHECK(SETTINGS);}
        u.labels.open=true;u.labels.row=1;CHECK(EDITOR);
        if(!record)for(int i=0;i<16;i++){
            u.b=(i<<16)|((i&1)?0xfff:0);
            u.a=i%2 ? STICKS(0,255,255,0) : STICKS(255,0,0,255);
            u.labels.row=i%(LABEL_BUTTONS+1);
            CHECK(EDITOR);
        }
        u.labels.row=1;
        u.labels.picking=true;
        for(int i=0;i<ICON_PAGES;i++){u.labels.cursor=i*ICON_PAGE;CHECK(ICONS);}
        u.labels.picking=false;u.labels.typing=true;u.labels.draft=u.labels.game.name;CHECK(TEXT);
        u.labels.open=false;u.launch=0;u.remaining=32;CHECK(LINK);
        if(!record){
            u.st=LINK|RETURNING;u.saved=u.rejoin=true;u.prefs.ds=1;
            u.dial=D_HOST;CHECK(LINK);
            assert(strstr(captions[W_message1],"Bluetooth") && strstr(captions[W_message2],"DS4"));
            u.dial=D_RETRY;CHECK(LINK);
            assert(strstr(captions[W_message2],ru ? "автоматически" : "automatically"));
            u.dial=D_FAILED;u.dial_code=4;CHECK(LINK);
            assert(strstr(captions[W_message3],ru ? "Переподключить Vita" : "Reconnect Vita"));
            u.dial=D_IDLE;u.dial_code=0;u.saved=u.rejoin=false;
        }
        u.st=LIVE;u.prefs.ds=1;CHECK(PLAY);
        u.prefs.ds=0;CHECK(PLAY);
        u.err=LOCK_HELD;u.launch=1;CHECK(LINK);
        draw(u);
        if(!record)for(int id=0;id<W_COUNT;id++){
            assert(!caption_width[id] || checked[id]);
            checked[id]=0;
        }
    }
    assert(!record);
    puts("OK native button captions fit the inset width in English and Russian");
    puts("OK PAF view bindings, both languages, all pages, controller artwork and recovery");
}
