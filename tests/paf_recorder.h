#pragma once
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
static int page,record,profiles,fail_image=-1,pages_drawn;
static int moving_panel,tint_updates,rim_uploads,glints_on,rim_on;
static float rotation_x,rotation_w,panel_y,panel_z,opacity,rim_rgb[3];
void native_hinge(int id,float x,float w,float y,float z,float alpha){
    assert(id==W_menu||id==W_colors||id==W_picker);
    assert(fabsf(x*x+w*w-1)<0.00001f && alpha>0 && alpha<=1);
    moving_panel=id;rotation_x=x;rotation_w=w;panel_y=y;panel_z=z;opacity=alpha;
}
void native_glints(int on){glints_on=on;}
void native_light(float red,float green,float blue){
    rim_rgb[0]=red;rim_rgb[1]=green;rim_rgb[2]=blue;tint_updates++;
    for(int i=0;i<3;i++)assert(rim_rgb[i]>=0 && rim_rgb[i]<=1);
}
static int row_icons[MAX_ROWS];
static u32 symbols_drawn[W_COUNT];
static char captions[W_COUNT][256];
static const char *name(int id) {assert(id>=0 && id<W_COUNT);return names[id];}
void native_page(int id) {pages_drawn++;page=id;if(record)printf("page %d\n",id);}
void native_visible(int id,int on){
    if(id==W_rim)rim_on=on;
    if(record)printf("show %s %d\n",name(id),!!on);
}
void native_text(int id,const char *s){
    native_visible(id,s!=NULL);
    snprintf(captions[id],sizeof captions[id],"%s",s ? s : "");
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
int native_image(int id,int w,int h,const uint32_t *p){
    assert(w<=960 && h<=544 && !(w%16));
    if(id==W_rim)rim_uploads++;
    if(id==W_diagram){
        assert(w==448 && h==192 && p);
        for(int y=20;y<=171;y++)
            for(int x=94;x<=353;x++) assert(p[y*960+x]==0);
    }
    native_visible(id,p!=NULL);
    if(id==fail_image){fail_image=-1;return 0;}
    if(w==32 && h==32){
        u32 hash=0;
        if(p){
            for(int y=0;y<32;y++)
                for(int x=0;x<32;x++)hash=hash*31u+p[y*960+x];
            assert(hash);
        }
        symbols_drawn[id]=hash;
    }
    if(!p||!record)return 1;
    char path[128];snprintf(path,sizeof path,"build/%s.rgba",name(id));
    FILE *f=fopen(path,"wb");assert(f);
    for(int y=0;y<h;y++)assert(fwrite(screen[y],4,w,f)==(size_t)w);
    fclose(f);
    printf("image %s %s\n",name(id),path);return 1;
}
void native_row(int i,const char *key,const char *val,int icon){
    assert(i<MAX_ROWS && strlen(key)<64 && strlen(val)<96);
    row_icons[i]=icon;
    if(record)printf("row %d %s %s\n",i,key,val);
}
void native_list(int n,int i){assert(i>=-1 && i<n && n<=MAX_ROWS);assert((i==-1)==!!profiles);if(record)printf("focus %d %d\n",n,i);}
