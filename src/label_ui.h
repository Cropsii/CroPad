// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

static const char *slot_name(const LabelView *v, bool ru) {
    static const char *const fallback[][GAME_SLOTS+1]={
        {"Off","Game 1","Game 2","Game 3","Game 4","Game 5","Game 6"},
        {"Выкл.","Игра 1","Игра 2","Игра 3","Игра 4","Игра 5","Игра 6"}
    };
    return v->slot && v->game.name.s[0] ? v->game.name.s : fallback[ru][v->slot];
}
static const char *label_button(int position,u8 swaps) {
    if (position==LABEL_L) return swaps&SWAP_L ? "L / L2" : "L / L1";
    if (position==LABEL_R) return swaps&SWAP_R ? "R / R2" : "R / R1";
    return zone_names[label_index(position,swaps)];
}

// Two pixels per unit on the controller, three in the picker.
static void icon_path(int x,int y,int scale,u32 color,const u8 *p,int n) {
    for (int j=2;j<n;j+=2)
        stroke(x+scale*p[j-2],y+scale*p[j-1],scale*(p[j]-p[j-2]),scale*(p[j+1]-p[j-1]),scale-1,color);
}
// Keep artwork in read-only byte arrays instead of expanding a drawing
// routine for every icon in both Vita executables. Each path stores its length.
enum { ART_END, ART_PATH, ART_ERASE, ART_RECT, ART_HOLE, ART_DOT, ART_CUT, ART_RING };
#define P(...) ART_PATH,sizeof((u8[]){__VA_ARGS__}),__VA_ARGS__,
#define F(...) ART_ERASE,sizeof((u8[]){__VA_ARGS__}),__VA_ARGS__,
#define R(a,b,d,e) ART_RECT,a,b,d,e,
#define H(a,b,d,e) ART_HOLE,a,b,d,e,
#define D(a,b,r) ART_DOT,a,b,r,
#define E(a,b,r) ART_CUT,a,b,r,
#define O(a,b,r) ART_RING,a,b,r,
#define B(a,b,d,e) P(a,b,d,b,d,e,a,e,a,b)
#define ICON(id,en,ru,...) [id]=(const u8[]){__VA_ARGS__ ART_END},
static const u8 *const icon_art[ICON_COUNT]={
#include "icons.inc"
};
#undef ICON
#undef B
#undef O
#undef E
#undef D
#undef H
#undef R
#undef F
#undef P

static void draw_icon(int x,int y,int icon,u32 c,u32 bg,int s) {
    if (icon<=ICON_NONE || icon>=ICON_COUNT) return;
    x-=6*s;y-=6*s;
    const u8 *p=icon_art[icon];
    while (*p!=ART_END) {
        int op=*p++;
        if (op==ART_PATH || op==ART_ERASE) {
            int n=*p++;
            icon_path(x,y,s,op==ART_PATH ? c : bg,p,n);
            p+=n;
        } else if (op==ART_RECT || op==ART_HOLE) {
            rect(x+s*p[0]-1,y+s*p[1]-1,s*(p[2]-p[0]+1),s*(p[3]-p[1]+1),op==ART_RECT ? c : bg);
            p+=4;
        } else {
            int cx=x+s*p[0],cy=y+s*p[1],radius=s*p[2];
            dot(cx,cy,radius,op==ART_CUT ? bg : c);
            if (op==ART_RING) dot(cx,cy,radius-s,bg);
            p+=3;
        }
    }
}
static void hint_icon(int x,int y,int icon,u32 c,u32 bg) {
    draw_icon(x,y,icon,c,bg,2);
}
static void zone_caption(Prefs p,const GameLabels *g,int zone,u8 swaps,int x,int y,bool on) {
    int i=label_index(zone,swaps);
    bool disabled=p.item[zone]==NONE, ru=p.item[LANGUAGE]==RUSSIAN;
    u32 bg=on ? GOLD : disabled ? BG : PANEL;
    u32 ink=on ? BG : disabled ? EDGE : INK;
    u32 accent=on || disabled ? ink : GOLD;
    const char *s=action_text(g,i,ru);
    int icon=g->icon[i];
    if (!*s && !icon) {
        text(x+150,y+70,title,ALIGN_CENTER,ink,zone_names[i]);
        mid(x+150,y+112,value(p,zone,swaps),on || disabled ? ink : DIM);
        return;
    }
    text(x+20,y+33,body,ALIGN_LEFT,ink,zone_names[i]);
    text(x+280,y+33,small,ALIGN_RIGHT,on || disabled ? ink : DIM,value(p,zone,swaps));
    rect(x+20,y+57,260,1,on ? BG : LINE);
    int room=icon ? 222 : 260;
    Font f=width(title,s)<=room ? title : width(body,s)<=room ? body : small;
    int start=x+150-(width(f,s)+(icon && *s ? 38 : 0))/2;
    if (icon) hint_icon(*s ? start+12 : x+150,y+113,icon,accent,bg);
    if (*s) text(start+(icon ? 38 : 0),y+113,f,ALIGN_LEFT,accent,s);
}
static void shoulder_caption(const GameLabels *g,int position,u8 swaps,int x,int y,bool on,bool ru) {
    int i=label_index(position,swaps);
    u32 bg=on ? GOLD : BG, fg=on ? BG : INK;
    box(x,y,300,36,6,on ? GOLD : EDGE);
    box(x+1,y+1,298,34,5,bg);
    const char *s=action_text(g,i,ru);
    if (g->icon[i]) {
        // Mirror the row around the screen centre, keeping artwork upright.
        bool right=position==LABEL_R;
        int edge=right ? x+300 : x,dir=right ? -1 : 1;
        int align=right ? ALIGN_RIGHT : ALIGN_LEFT;
        text(edge+7*dir,y+18,small,align,fg,label_button(position,swaps));
        rect(edge+61*dir,y+7,1,22,on ? BG : EDGE);
        hint_icon(edge+80*dir,y+18,g->icon[i],fg,bg);
        text(edge+99*dir,y+18,small,align,on ? BG : DIM,s);
    }else{
        text(x+9,y+18,small,ALIGN_LEFT,fg,label_button(position,swaps));
        rect(x+68,y+7,1,22,on ? BG : EDGE);
        if(!*s)s=tr(ru,"Shoulder button","Кнопка на корпусе");
        text(x+82,y+18,small,ALIGN_LEFT,on ? BG : DIM,s);
    }
}
static void keyboard_view(const LabelView *v,bool ru) {
    text(40,40,title,ALIGN_LEFT,INK,v->row ? tr(ru,"Button label","Подпись кнопки") :
         tr(ru,"Game name","Название игры"));
    key(592,40,30,"L",INK);
    text(634,40,body,ALIGN_LEFT,DIM,v->uppercase ? "ABC" : "abc");
    key(748,40,30,"R",INK);
    text(790,40,body,ALIGN_LEFT,DIM,v->russian ? "РУС" : "ENG");
    box(40,81,880,59,5,PANEL);
    text(61,110,body,ALIGN_LEFT,DIM,v->row ? label_button(v->row-1,v->swaps) : tr(ru,"Game","Игра"));
    text(160,110,title,ALIGN_LEFT,INK,v->draft.s);
    rect(162+width(title,v->draft.s),96,3,29,GOLD);
    char count[32];
    snprintf(count,sizeof count,"%d / %d",caption_length(&v->draft),LABEL_LENGTH);
    text(897,110,body,ALIGN_RIGHT,DIM,count);
    for (int i=0;i<KEY_ROWS*KEY_COLS;i++) {
        char c[3];
        caption_key(i,v->russian,v->uppercase,c);
        int x=KEY_X+i%KEY_COLS*KEY_W,y=KEY_Y+i/KEY_COLS*KEY_H;
        bool active=v->cursor==i;
        box(x+3,y+3,KEY_W-6,KEY_H-6,5,active ? GOLD : PANEL);
        if (c[0]==' ') {
            u32 col=active ? BG : INK;
            rect(x+24,y+39,33,3,col);
            rect(x+24,y+32,3,8,col);
            rect(x+54,y+32,3,8,col);
        } else mid(x+KEY_W/2,y+KEY_H/2,c,active ? BG : INK);
    }
    mid(480,456,tr(ru,"Tap a key or use the D-pad and X","Коснись буквы или используй крестовину и X"),DIM);
    rect(30,481,900,1,LINE);
    face(42,509,1,8,INK,BG);
    text(64,509,small,ALIGN_LEFT,INK,tr(ru,"Cancel","Отмена"));
    face(302,509,3,8,INK,BG);
    text(326,509,small,ALIGN_LEFT,INK,tr(ru,"Backspace","Стереть букву"));
    key(742,509,68,"START",GOLD);
    text(826,509,body,ALIGN_LEFT,GOLD,tr(ru,"Done","Готово"));
}
static const char *icon_group(int page,bool ru) {
    static const char *const groups[2][ICON_PAGES]={
        {"Shooting","Melee","Abilities","Movement","Inventory","Commands"},
        {"Стрельба","Ближний бой","Способности","Движение","Предметы","Команды"}
    };
    return groups[ru][page];
}
static void icon_picker(const LabelView *v,bool ru) {
    int page=v->cursor/ICON_PAGE;
    key(32,39,32,"L",INK);
    key(426,39,32,"R",INK);
    mid(245,39,icon_group(page,ru),GOLD);
    text(506,39,body,ALIGN_LEFT,INK,slot_name(v,ru));
    text(930,39,body,ALIGN_RIGHT,GOLD,label_button(v->row-1,v->swaps));
    rect(30,76,900,1,LINE);
    char count[24];
    snprintf(count,sizeof count,"%d / %d",page+1,ICON_PAGES);
    text(32,103,small,ALIGN_LEFT,DIM,tr(ru,"ICON LIBRARY","ЗНАЧКИ"));
    text(455,103,small,ALIGN_RIGHT,DIM,count);
    for (int j=0;j<ICON_PAGES;j++) rect(170+j*25,101,19,4,j==page ? GOLD : LINE);
    for (int j=0;j<ICON_PAGE;j++) {
        int x=ICON_X+j%ICON_COLS*ICON_W,y=ICON_Y+j/ICON_COLS*ICON_H;
        int cell=page*ICON_PAGE+j;
        bool active=cell==v->cursor;
        u32 bg=active ? GOLD : PANEL;
        box(x+3,y+4,ICON_W-6,ICON_H-8,6,bg);
        draw_icon(x+ICON_W/2,y+ICON_H/2,icon_grid[cell].id,active ? BG : INK,bg,3);
    }
}
static void label_editor(const UI *u) {
    const LabelView *v=&u->labels;
    bool ru=u->prefs.item[LANGUAGE]==RUSSIAN;
    if (v->typing) { keyboard_view(v,ru); return; }
    if (v->picking) icon_picker(v,ru);
    else {
        text(32,38,title,ALIGN_LEFT,INK,tr(ru,"L/R and labels","L/R и подписи"));
        key(536,38,31,"L",INK);
        key(898,38,31,"R",INK);
        mid(732,38,slot_name(v,ru),GOLD);
        rect(30,76,900,1,LINE);

        if (v->slot) {
            text(30,109,small,ALIGN_LEFT,DIM,tr(ru,"BUTTON","КНОПКА"));
            text(137,109,small,ALIGN_LEFT,DIM,tr(ru,"LABEL","ПОДПИСЬ"));
            text(419,109,small,ALIGN_CENTER,DIM,tr(ru,"ICON","ЗНАЧОК"));
            for (int row=0; row<=LABEL_BUTTONS; row++) {
                int i=label_index(row-1,v->swaps),y=151+row*47;
                bool selected=row==v->row;
                u32 bg=selected ? GOLD : BG;
                if (selected) box(30,y-21,430,42,4,bg);
                const char *s=i<0 ? slot_name(v,ru) : action_text(&v->game,i,ru);
                text(46,y,body,ALIGN_LEFT,selected ? BG : INK,i<0 ? tr(ru,"Game","Игра") : label_button(row-1,v->swaps));
                text(137,y,width(body,s)>238 ? small : body,ALIGN_LEFT,selected ? BG : *s ? INK : EDGE,*s ? s : "-");
                if (i<0) continue;
                if (selected) { chevron(386,y,-1,BG); chevron(449,y,1,BG); }
                if (v->game.icon[i]) hint_icon(419,y,v->game.icon[i],selected ? BG : GOLD,bg);
                else mid(419,y,"-",selected ? BG : EDGE);
            }
        } else {
            text(32,196,title,ALIGN_LEFT,INK,tr(ru,"Labels are off","Подписи выключены"));
            text(32,257,body,ALIGN_LEFT,DIM,tr(ru,"Choose one of six games.","Выбери одну из шести игр."));
            text(32,294,body,ALIGN_LEFT,DIM,tr(ru,"Each game saves its own L/R layout.","У каждой игры своя раскладка L/R."));
            face(43,372,2,7,GOLD,BG);
            text(68,372,body,ALIGN_LEFT,GOLD,tr(ru,"Choose slot 1","Выбрать первую игру"));
            text(68,407,body,ALIGN_LEFT,INK,v->game.name.s[0] ? v->game.name.s : tr(ru,"Game 1","Игра 1"));
        }
    }
    rect(479,98,1,356,LINE);
    int position=v->row-1;
    console_view(*u,504,137,position);
    if (v->slot && position>=0) {
        int i=label_index(position,v->swaps);
        const char *caption=action_text(&v->game,i,ru);
        int icon=v->picking ? icon_grid[v->cursor].id : v->game.icon[i];
        box(504,345,432,50,5,PANEL);
        text(523,370,body,ALIGN_LEFT,INK,label_button(position,v->swaps));
        rect(601,354,1,32,EDGE);
        if (icon) hint_icon(630,370,icon,GOLD,PANEL);
        if (!*caption && !icon)
            caption=position>=LABEL_L ? tr(ru,"Shoulder button","Кнопка на корпусе") :
                value(u->prefs,position,v->swaps);
        text(icon ? 655 : 623,370,body,ALIGN_LEFT,GOLD,caption);
    } else {
        mid(720,370,tr(ru,"L and R switch games","L и R переключают игры"),DIM);
    }
    if (v->picking) {
        const IconEntry *e=&icon_grid[v->cursor];
        mid(720,435,ru ? e->ru : e->en,GOLD);
        rect(30,481,900,1,LINE);
        face(42,509,1,8,INK,BG);
        text(64,509,small,ALIGN_LEFT,INK,tr(ru,"Cancel","Отмена"));
        face(264,509,3,8,INK,BG);
        text(288,509,small,ALIGN_LEFT,INK,tr(ru,"Remove icon","Убрать значок"));
        face(666,509,2,8,GOLD,BG);
        text(692,509,small,ALIGN_LEFT,GOLD,tr(ru,"Select or tap","Выбрать или коснуться"));
        return;
    }
    face(520,434,0,8,GOLD,BG);
    text(547,434,small,ALIGN_LEFT,GOLD,tr(ru,"Change L/R layout","Сменить раскладку L/R"));
    text(926,434,body,ALIGN_RIGHT,INK,value(u->prefs,LAYOUT,v->swaps));
    rect(30,481,900,1,LINE);
    face(42,509,1,8,INK,BG);
    text(64,509,small,ALIGN_LEFT,INK,tr(ru,"Back","Назад"));
    if (!v->slot) return;
    if (v->row) {
        face(221,509,3,8,INK,BG);
        text(244,509,small,ALIGN_LEFT,INK,tr(ru,"Clear","Очистить"));
        chevron(424,509,-1,INK); chevron(446,509,1,INK);
        text(469,509,small,ALIGN_LEFT,INK,tr(ru,"144 icons","144 значка"));
    }
    face(744,509,2,7,GOLD,BG);
    text(769,509,small,ALIGN_LEFT,GOLD,tr(ru,"Edit text","Изменить текст"));
}
