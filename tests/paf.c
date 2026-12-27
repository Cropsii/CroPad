// Host recorder for layout checks without pretending to run the Vita library.
#include <assert.h>
#include "paf_view.h"
static const char *names[]={
#define WIDGET(name,parent,cap) #name,
#include "widgets.inc"
#undef WIDGET
};
static const int caption_width[]={
#define WIDGET(name,parent,cap) cap,
#include "widgets.inc"
#undef WIDGET
};
static unsigned checked[W_COUNT];
static int page,record,profiles;
static const char *name(int id) {assert(id>=0 && id<W_COUNT);return names[id];}
void native_page(int id) {page=id;if(record)printf("page %d\n",id);}
void native_visible(int id,int on){if(record)printf("show %s %d\n",name(id),!!on);}
void native_text(int id,const char *s){
    native_visible(id,s!=NULL);
    // Use the bundled 19px semibold metrics as a conservative check for
    // native 18px labels. The PAF layout also constrains the actual text.
    if(s && caption_width[id]){
        if(width(body,s)>caption_width[id])
            fprintf(stderr,"%s: %s (%d > %d)\n",name(id),s,width(body,s),caption_width[id]);
        assert(width(body,s)<=caption_width[id]);
        checked[id]++;
    }
    if(s){assert(strlen(s)<256);if(record)printf("text %s %s\n",name(id),s);}
}
void native_pressed(int id,int on){if(id==W_footer0)profiles=on;if(record)printf("press %s %d\n",name(id),!!on);}
void native_mapping(int id,int selected,int held){
    assert(id>=W_map0 && id<=W_map5);
    if(record)printf("map %s %d %d\n",name(id),selected,held);
}
void native_progress(int id,int n){native_visible(id,n>=0);if(record)printf("progress %s %d\n",name(id),n);}
void native_image(int id,int w,int h,const uint32_t *p){
    assert(w<=960 && h<=544 && !(w%16));
    if(id==W_diagram){
        assert(w==448 && h==192 && p);
        for(int y=20;y<=171;y++)
            for(int x=94;x<=353;x++) assert(p[y*960+x]==0);
    }
    native_visible(id,p!=NULL);
    if(!p||!record)return;
    char path[128];snprintf(path,sizeof path,"build/%s.rgba",name(id));
    FILE *f=fopen(path,"wb");assert(f);
    for(int y=0;y<h;y++)assert(fwrite(screen[y],4,w,f)==(size_t)w);
    fclose(f);
    printf("image %s %s\n",name(id),path);
}
void native_row(int i,const char *key,const char *val){
    assert(i<MAX_ROWS && strlen(key)<64 && strlen(val)<96);
    if(record)printf("row %d %s %s\n",i,key,val);
}
void native_list(int n,int i){assert(i>=-1 && i<n && n<=MAX_ROWS);assert((i==-1)==!!profiles);if(record)printf("focus %d %d\n",n,i);}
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

int main(int argc,char **argv){
    if(argc>1 && !strcmp(argv[1],"--waves")){preview();return 0;}
    record=argc>1;
    if(!record)test_waves();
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
