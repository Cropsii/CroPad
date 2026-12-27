// Host recorder for layout checks without pretending to run the Vita library.
#include <assert.h>
#include "paf_view.h"
static const char *names[]={
#define WIDGET(name,parent) #name,
#include "widgets.inc"
#undef WIDGET
};
static int page,record,profiles;
static const char *name(int id) {assert(id>=0 && id<W_COUNT);return names[id];}
void native_page(int id) {page=id;if(record)printf("page %d\n",id);}
void native_visible(int id,int on){if(record)printf("show %s %d\n",name(id),!!on);}
void native_text(int id,const char *s){
    native_visible(id,s!=NULL);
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
int main(int argc,char **argv){
    record=argc>1;
    native_backdrop();
    for(int ru=record;ru<2;ru++){
        UI u={.prefs=defaults,.launch=1,.battery=84,.a=CENTER,.b=8u<<16};
        u.prefs.item[LANGUAGE]=ru;
        LabelBank bank=initial_labels;bank.slot=1;select_game(&u.labels,&bank);
#define CHECK(mode) do {if(!record||!strcmp(argv[1],#mode)){native_present(&u);assert(page==PAGE_##mode);if(record)return 0;}}while(0)
        CHECK(SETTINGS);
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
    }
    assert(!record);
    puts("OK PAF view bindings, both languages, all pages, controller artwork and recovery");
}
