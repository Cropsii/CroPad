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

// Small, high-contrast symbols. The same shapes appear in the picker and in play.
static void hint_icon(int x,int y,int icon,u32 c,u32 bg) {
    switch (icon) {
    case ICON_BOLT:
        for (int j=0;j<11;j++) {
            rect(x+1-j,y-11+j,5+j/2,1,c);
            rect(x-5+j/2,y+11-j,5+j/2,1,c);
        }
        rect(x-9,y,19,1,c);
        break;
    case ICON_BOMB:
        dot(x-2,y+3,8,c); dot(x-5,y,2,bg);
        stroke(x+1,y-4,5,-5,2,c);
        dot(x+10,y-9,1,c); dot(x+6,y-13,1,c);
        break;
    case ICON_HEART:
        dot(x-5,y-4,6,c); dot(x+5,y-4,6,c);
        for (int j=0;j<=10;j++) rect(x-10+j,y+j,21-2*j,1,c);
        break;
    case ICON_TARGET:
        dot(x,y,10,c); dot(x,y,8,bg); dot(x,y,2,c);
        for (int d=-1;d<=1;d+=2) {
            stroke(x+6*d,y,d*6,0,1,c); stroke(x,y+6*d,0,d*6,1,c);
        }
        break;
    case ICON_SHIELD:
        for (int j=0;j<=20;j++) {
            int w=j<10 ? 9 : 9-(j-10)*(j-10)/11;
            rect(x-w,y-10+j,2*w+1,1,c);
            if (j>=3 && w>3) rect(x,y-10+j,w-2,1,bg);
        }
        break;
    case ICON_KEY:
        dot(x-5,y-5,6,c); dot(x-5,y-5,3,bg);
        stroke(x-1,y-1,11,11,1,c);
        stroke(x+6,y+6,3,-3,1,c); stroke(x+9,y+9,3,-3,1,c);
        break;
    case ICON_CARD:
        box(x-8,y-11,17,23,2,c);
        for (int j=-5;j<=5;j++) {
            int d=j<0 ? -j : j;
            rect(x-5+d,y+j,11-2*d,1,bg);
        }
        break;
    case ICON_SWORD:
        stroke(x-10,y+10,16,-16,2,c);
        stroke(x-9,y,9,9,1,c);
        for (int j=0;j<5;j++) rect(x+6,y-10+j,5-j,1,c);
        break;
    }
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
    text(x+9,y+18,small,ALIGN_LEFT,fg,label_button(position,swaps));
    rect(x+68,y+7,1,22,on ? BG : EDGE);
    const char *s=action_text(g,i,ru);
    if (g->icon[i]) hint_icon(x+86,y+18,g->icon[i],fg,bg);
    if (!*s && !g->icon[i]) s=tr(ru,"Shoulder button","Кнопка на корпусе");
    text(x+(g->icon[i] ? 103 : 82),y+18,small,ALIGN_LEFT,on ? BG : DIM,s);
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
static void label_editor(const UI *u) {
    const LabelView *v=&u->labels;
    bool ru=u->prefs.item[LANGUAGE]==RUSSIAN;
    if (v->typing) { keyboard_view(v,ru); return; }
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
    rect(479,98,1,356,LINE);
    int position=v->row-1;
    console_view(*u,504,137,position);
    if (v->slot && position>=0) {
        int i=label_index(position,v->swaps);
        const char *caption=action_text(&v->game,i,ru);
        int icon=v->game.icon[i];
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
        text(469,509,small,ALIGN_LEFT,INK,tr(ru,"Change icon","Сменить значок"));
    }
    face(744,509,2,7,GOLD,BG);
    text(769,509,small,ALIGN_LEFT,GOLD,tr(ru,"Edit text","Изменить текст"));
}
