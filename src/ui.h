// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdio.h>
#include "graphics.h"
#include "version.h"
#include "file_issue.h"
#include "settings.h"
#include "sampling.h"
#include "labels.h"

typedef struct {
    int launch,st,err,scan,tx,counts,battery,ready,remaining;
    u32 b,a,hold,fw,nid,actual_fw;
    FileIssue io;
    Prefs prefs;
    LabelView labels;
    Rates rates;
    u32 finger[2],feedback;
    bool sensor_error,saved,rejoin;
    int notice;  // Non-blocking connection problem shown alongside START.
    int dial,dial_code;
    int row;
    bool coloring;
    u8 draft_color;
    uint16_t wave_x,wave_y;
    bool menu,no_front,no_back,record_error,reset_error;
} UI;

static const char *tr(bool ru, const char *en, const char *rus) {
    return ru ? rus : en;
}

static const char *startup_error(bool ru,int err) {
    switch(err){
    case -102:return tr(ru,"Turn on Bluetooth, then press START","Включи Bluetooth и нажми START");
    case STORAGE_ERROR:return tr(ru,"Check memory card space","Проверь место на карте");
    case LOCK_HELD:return tr(ru,"Another session is active","Есть другой сеанс");
    case -105:return tr(ru,"Firmware 3.65 required","Нужна прошивка 3.65");
    case -106:case -107:return tr(ru,"Unsupported Bluetooth module","Модуль Bluetooth не подходит");
    case -101:case -117:return tr(ru,"Driver busy. Wait a moment","Драйвер занят. Подожди немного");
    case -119:return tr(ru,"Bluetooth timed out","Bluetooth не ответил");
    case -120:return tr(ru,"Old driver. Restart Vita","Старый драйвер. Перезагрузи Vita");
    default:return tr(ru,"Connection lost. Press START","Нет связи. Нажми START");
    }
}
static const char *const zone_names[] = {"L2", "R2", "L3", "R3", "L1", "R1"};
static const char *row_name(bool ru, int i) {
    switch (i) {
    case DEAD: return tr(ru,"Stick deadzone","Мёртвая зона");
    case TIMER: return tr(ru,"Blank after","Чёрный экран");
    case LAYOUT: return tr(ru,"Physical L / R","Кнопки L / R");
    case RATE: return tr(ru,"Polling rate","Частота опроса");
    case THEME: return tr(ru,"Theme","Тема");
    case LANGUAGE: return "Language / Язык";
    default: return zone_names[i];
    }
}
static const char *value(Prefs p, int i, u8 swaps) {
    static const char *const layouts[]={"L1 / R1","L2 / R1","L1 / R2","L2 / R2"};
    static const char *const sides[][4] = {
        {"Rear","Front","Both","Off"}, {"Сзади","Экран","Обе","Выкл."}
    };
    static const char *const dead[] = {"0%","5%","9%","14%","19%"};
    static const char *const times[][4] = {
        {"Manual","15 sec","30 sec","60 sec"}, {"Вручную","15 сек","30 сек","60 сек"}
    };
    static const char *const rates[][3] = {
        {"500 Hz","250 Hz","125 Hz"}, {"500 Гц","250 Гц","125 Гц"}
    };
    bool ru = p.item[LANGUAGE] == RUSSIAN;
    int n = p.item[i];
    switch (i) {
    case DEAD: return dead[n];
    case TIMER: return times[ru][n];
    case LAYOUT: return layouts[swaps];
    case RATE: return rates[ru][n];
    case THEME: return n==CLASSIC_THEME ? tr(ru,"Classic","Классика") : "Vita";
    case LANGUAGE: return tr(ru,"English","Русский");
    default: return sides[ru][n];
    }
}

static void key(int x, int y, int w, const char *name, u32 c) {
    box(x,y-13,w,27,5,c);
    text(x+w/2,y,small,ALIGN_CENTER,BG,name);
}
static void battery(int right, int y, int percent) {
    if (percent < 0 || percent > 100) return;
    char s[8];
    snprintf(s,sizeof s,"%d%%",percent);
    text(right-48,y,small,ALIGN_RIGHT,INK,s);
    u32 color = percent < 16 ? WARN : INK;
    box(right-37,y-8,33,17,3,color);
    rect(right-35,y-6,29,13,BG);
    rect(right-33,y-4,25*percent/100,9,color);
    rect(right-3,y-3,3,7,color);
}
static void header(UI u) {
    bool ru = u.prefs.item[LANGUAGE] == RUSSIAN;
    mark(30,22,4,GOLD);
    text(74,35,title,ALIGN_LEFT,INK,"CroPad");
    text(201,40,small,ALIGN_LEFT,DIM,CROPAD_VERSION);
    if (!u.err) {
        bool editing = u.launch == 1 && !u.menu;
        if (editing) key(339,36,29,"R",INK);
        text(380,36,body,ALIGN_LEFT,DIM,tr(ru,"Profile","Профиль"));
        text(480,36,body,ALIGN_LEFT,INK,u.prefs.ds ? "DS4" : "HID");
        if (u.prefs.ds && (editing || u.menu)) {
            key(595,36,29,"L",INK);
            text(636,36,body,ALIGN_LEFT,DIM,tr(ru,"Gyro","Гиро"));
            text(698,36,body,ALIGN_LEFT,u.prefs.gyro ? GOLD : INK,
                 u.prefs.gyro ? tr(ru,"On","Вкл.") : tr(ru,"Off","Выкл."));
        }
    }
    battery(929,36,u.battery);
    rect(30,72,900,1,LINE);
}
static void chevron(int x, int y, int dir, u32 color) {
    stroke(x,y,-dir*5,-6,1,color);
    stroke(x,y,-dir*5,6,1,color);
}
static void stick(int x, int y, int radius, u8 a, u8 b) {
    bool active = a != 128 || b != 128;
    int size = radius/2, travel = radius-size;
    int dx = ((int)a-128)*travel/128, dy = ((int)b-128)*travel/128;
    dot(x,y,radius,EDGE);
    dot(x,y,radius-2,BLACK_INK);
    rect(x-radius+3,y,2*radius-5,1,LINE);
    rect(x,y-radius+3,1,2*radius-5,LINE);
    dot(x+dx,y+dy,size,active ? GOLD : DIM);
    dot(x+dx,y+dy,size-2,active ? GOLD : LINE);
}
static void face(int x, int y, int i, int r, u32 fg, u32 bg) {
    if (i == 0) {
        stroke(x,y-r,-r,2*r-1,1,fg);
        stroke(x,y-r,r,2*r-1,1,fg);
        rect(x-r,y+r-2,2*r+1,2,fg);
    } else if (i == 1) {
        dot(x,y,r,fg);
        dot(x,y,r-2,bg);
    } else if (i == 2) {
        stroke(x-r+1,y-r+1,2*r-2,2*r-2,1,fg);
        stroke(x+r-1,y-r+1,2-2*r,2*r-2,1,fg);
    } else {
        rect(x-r,y-r,2*r+1,2*r+1,fg);
        rect(x-r+2,y-r+2,2*r-3,2*r-3,bg);
    }
}
static const u32 face_colors[] = {RGB(0x71d9b7),RGB(0xff8989),RGB(0x85baff),RGB(0xe9a4cf)};
static const int face_bits[] = {8,2,1,4};
static void buttons_view(u32 b, int lx, int rx, int y, bool compact) {
    const int dx[] = {0,1,0,-1}, dy[] = {-1,0,1,0};
    int hat = (b>>16)&15, step = compact ? 19 : 39, r = compact ? 7 : 15;
    for (int i = 0; i < 4; i++) {
        int x = lx + dx[i]*step, cy = y + dy[i]*step;
        bool on = hat < 8 && ((hat+9-2*i)%8)<3;
        box(x-r,cy-r,2*r+1,2*r+1,3,on ? GOLD : LINE);
        for (int k = 0; k < r/2; k++) {
            int shift = r/4-k;
            if (i%2) rect(x+shift*dx[i],cy-k,2,2*k+1,on ? BG : DIM);
            else rect(x-k,cy+shift*dy[i],2*k+1,2,on ? BG : DIM);
        }
        x = rx + dx[i]*step;
        on = (b & face_bits[i]) != 0;
        u32 bg = on ? face_colors[i] : BLACK_INK;
        dot(x,cy,r+2,bg);
        face(x,cy,i,compact ? 5 : 9,on ? BG : face_colors[i],bg);
    }
}

// Scaled console view. The inset screen mirrors the four touch assignments.
static void console_view(UI u, int x, int y, int position) {
    for (int i = 0; i < 2; i++) {
        int sx = x+24+i*314;
        bool selected=position==LABEL_L+i;
        text(sx+35,y-26,small,ALIGN_CENTER,selected || (u.labels.swaps&(1<<i)) ? GOLD : DIM,
             zone_names[label_index(LABEL_L+i,u.labels.swaps)]);
        box(sx,y-8,70,24,11,selected ? GOLD : EDGE);
        box(sx+2,y-6,66,21,9,selected || (u.b & (16<<i)) ? GOLD : LINE);
    }
    box(x,y,432,192,78,EDGE);
    box(x+2,y+2,428,188,76,BLACK_INK);
    box(x+6,y+6,420,180,72,LINE);
    box(x+7,y+7,418,178,71,PANEL);
    box(x+86,y+10,260,172,8,BLACK_INK);
    dot(x+353,y+17,5,BLACK_INK);
    dot(x+353,y+17,2,EDGE);
    for (int i = 0; i < 4; i++) {
        int cx = x+95+(i%2)*122, cy = y+20+(i/2)*77;
        bool pressed = (u.b & masks[i]) != 0;
        bool selected = i == position;
        u32 color = selected || pressed ? GOLD : LINE;
        rect(cx,cy,120,75,color);
        if (!pressed) rect(cx+2,cy+2,116,71,selected ? RGB(0x363022) : BG);
        mid(cx+60,cy+24,zone_names[label_index(i,u.labels.swaps)],pressed ? BG : selected ? GOLD : INK);
        text(cx+60,cy+51,small,ALIGN_CENTER,pressed ? BG : DIM,value(u.prefs,i,u.labels.swaps));
    }
    buttons_view(u.b,x+45,x+387,y+64,true);
    stick(x+55,y+123,21,u.a,u.a>>8);
    stick(x+377,y+123,21,u.a>>16,u.a>>24);
    for (int i = 0; i < 2; i++)
        box(x+351+i*21,y+153,17,7,3,u.b & (256<<i) ? GOLD : EDGE);
    dot(x+69,y+157,7,EDGE);
    dot(x+69,y+157,5,BG);
}
static void exit_hint(int x, bool ru, bool menu) {
    key(x,509,76,"SELECT",DIM);
    mid(x+90,509,"+",DIM);
    key(x+105,509,65,"START",DIM);
    const char *action = menu ? tr(ru,"Tap for menu / Hold to exit","Нажать для меню / Удержать для выхода") :
        tr(ru,"Hold to exit","Удержать для выхода");
    text(x+182,509,small,ALIGN_LEFT,DIM,action);
}
#include "label_ui.h"

static void settings_view(UI u) {
    if (u.labels.open) { label_editor(&u); return; }
    bool ru = u.prefs.item[LANGUAGE] == RUSSIAN;
    header(u);
    text(32,102,small,ALIGN_LEFT,DIM,tr(ru,"SETTINGS","НАСТРОЙКИ"));
    const char *label_menu=tr(ru,"L/R and labels","L/R и подписи");
    face(432-width(small,label_menu)-18,102,1,8,GOLD,BG);
    text(432,102,small,ALIGN_RIGHT,GOLD,label_menu);
    text(500,102,small,ALIGN_LEFT,DIM,tr(ru,"INPUT TEST","ПРОВЕРКА КНОПОК"));
    if (u.labels.slot) text(930,102,small,ALIGN_RIGHT,GOLD,slot_name(&u.labels,ru));
    rect(466,96,1,372,LINE);
    for (int i = 0; i < NROWS; i++) {
        int y = 137+i*33+(i>=DEAD ? 10 : 0)+(i>=THEME ? 10 : 0);
        bool active = i == u.row;
        if (i == DEAD || i == THEME) rect(32,y-22,402,1,LINE);
        if (active) {
            box(30,y-16,406,32,4,GOLD);
            chevron(246,y,-1,BG);
            chevron(415,y,1,BG);
        }
        text(46,y,body,ALIGN_LEFT,active ? BG : INK,i<4 ? zone_names[label_index(i,u.labels.swaps)] : row_name(ru,i));
        mid(331,y,value(u.prefs,i,u.labels.swaps),active ? BG : DIM);
    }
    console_view(u,499,163,u.row<4 ? u.row : -1);
    const char *issue = u.record_error ? tr(ru,"Could not save changes","Не удалось сохранить изменения") :
        u.no_front ? tr(ru,"Touchscreen unavailable","Сенсорный экран недоступен") :
        u.no_back ? tr(ru,"Rear touch pad unavailable","Задняя панель недоступна") : NULL;
    const char *status = u.row==THEME ? tr(ru,"Applies on next launch","После перезапуска") :
        !u.menu ? tr(ru,"D-pad to navigate and adjust","Выбор и настройка крестовиной") :
        u.st & LIVE ? tr(ru,"Input paused","Ввод приостановлен") :
        u.st & EXPIRED ? tr(ru,"Search ended","Поиск завершён") :
        u.st & RETURNING ? tr(ru,"Waiting for previous device","Жду прежнее устройство") :
        u.ready ? tr(ru,"Gamepad ready","Геймпад готов") : tr(ru,"Connecting","Подключение");
    if(u.notice)mid(715,402,startup_error(ru,u.notice),INK);
    else mid(715,402,issue ? issue : status,issue ? WARN : INK);
    if (u.menu || u.saved) {
        const char *action = u.menu ? tr(ru,"Disconnect","Отключить") :
            tr(ru,"Hold to forget PC","Удержать, чтобы забыть ПК");
        int x = 715-width(small,action)/2;
        face(x-14,437,0,8,INK,BG);
        text(x+12,437,small,ALIGN_LEFT,DIM,action);
    } else {
        const char *action = tr(ru,"Change value","Изменить значение");
        int x = 715-width(small,action)/2;
        face(x-14,437,2,7,INK,BG);
        text(x+12,437,small,ALIGN_LEFT,DIM,action);
    }
    rect(30,481,900,1,LINE);
    face(42,509,3,8,INK,BG);
    text(64,509,small,ALIGN_LEFT,INK,tr(ru,"Reset settings","Сброс настроек"));
    exit_hint(296,ru,false);
    const char *start = u.menu ? tr(ru,"Resume","Вернуться") :
        u.notice ? tr(ru,"Retry","Повторить") :
        u.saved ? tr(ru,"My PC","Мой ПК") : tr(ru,"Connect","Подключить");
    key(848-width(body,start),509,68,"START",GOLD);
    text(930,509,body,ALIGN_RIGHT,GOLD,start);
}

static void game_zone(UI u, int i) {
    int x = i%2 ? 648 : 12, y = i/2 ? 358 : 12;
    bool pressed = (u.b & masks[i]) != 0;
    bool disabled = u.prefs.item[i] == NONE;
    u32 bg = pressed ? GOLD : disabled ? BG : PANEL;
    u32 fg = pressed ? BG : disabled ? EDGE : INK;
    box(x,y,300,174,8,bg);
    if (u.labels.slot) {
        zone_caption(u.prefs,&u.labels.game,i,u.labels.swaps,x,y,pressed);
        return;
    }
    // Outer corner marks distinguish the touch targets from the physical buttons.
    int dx = i%2 ? -1 : 1, dy = i/2 ? -1 : 1;
    int cx = x+(dx>0 ? 17 : 282), cy = y+(dy>0 ? 17 : 156);
    u32 accent = pressed ? BG : disabled ? LINE : GOLD;
    stroke(cx,cy,dx*20,0,1,accent);
    stroke(cx,cy,0,dy*20,1,accent);
    text(x+150,y+70,title,ALIGN_CENTER,fg,zone_names[label_index(i,u.labels.swaps)]);
    mid(x+150,y+112,value(u.prefs,i,u.labels.swaps),pressed || disabled ? fg : DIM);
}
static void game_status(UI u, bool ru) {
    char s[96];
    const char *profile = !u.prefs.ds ? "Bluetooth HID" :
        u.feedback & 0x1000000 ? tr(ru,"DS4 Full","DS4 Полный") : tr(ru,"DS4 Basic","DS4 Базовый");
    text(337,33,body,ALIGN_LEFT,INK,profile);
    battery(623,33,u.battery);
    rect(337,58,286,1,LINE);
    if (u.st & PAUSED) {
        text(480,119,title,ALIGN_CENTER,WARN,tr(ru,"Paused","Пауза"));
        return;
    }
    text(480,84,small,ALIGN_CENTER,DIM,u.labels.slot ? slot_name(&u.labels,ru) :
         tr(ru,"POLLING RATE","ЧАСТОТА ОПРОСА"));
    snprintf(s,sizeof s,tr(ru,"%u Hz","%u Гц"),(unsigned)u.rates.reads);
    text(480,118,title,ALIGN_CENTER,GOLD,u.rates.valid ? s : value(u.prefs,RATE,u.labels.swaps));
    if (u.rates.valid) {
        if (u.rates.stamps)
            snprintf(s,sizeof s,tr(ru,"New  %u/s     HID  %u/s","Новых  %u/с     HID  %u/с"),
                     (unsigned)u.rates.fresh,(unsigned)u.rates.sent);
        else snprintf(s,sizeof s,tr(ru,"HID  %u/s","HID  %u/с"),(unsigned)u.rates.sent);
        text(480,161,small,ALIGN_CENTER,DIM,s);
    }
}
static void ds_controls(UI u, bool ru) {
    // Match the native front-panel coordinates in ds_extra.h at half resolution.
    box(326,195,308,148,8,PANEL);
    u32 light = u.feedback & 0xffffff;
    rect(342,195,276,5,light ? RGB(light) : EDGE);
    for (int x = 340; x <= 620; x += 14)
        for (int y = 214; y <= 326; y += 14)
            if (y < 238 || y > 300 || x < 355 || x > 605) dot(x,y,1,EDGE);
    mid(480,254,tr(ru,"Touchpad","Тачпад"),INK);
    const char *state = u.sensor_error ? tr(ru,"Sensor unavailable","Датчик недоступен") :
        !(u.feedback & 0x1000000) ? tr(ru,"Waiting for PC request","Жду запрос от ПК") :
        u.prefs.gyro ? tr(ru,"Gyro on","Гироскоп включён") : tr(ru,"Two-finger input","Два касания");
    text(480,285,small,ALIGN_CENTER,u.sensor_error ? WARN : DIM,state);
    for (int i = 0; i < 2; i++) {
        Ds4Touch q = unpack_touch(u.finger[i]);
        if (q.active) {
            int x = 336+q.x*287/1919, y = 205+q.y*127/941;
            dot(x,y,10,BG);
            dot(x,y,8,i ? INK : GOLD);
        }
    }
    for (int i = 0; i < 2; i++) {
        int x = 328+i*168;
        bool pressed = (u.finger[0] & (i ? SOFT_CLICK : SOFT_PS)) != 0;
        box(x,425,136,42,5,pressed ? GOLD : LINE);
        mid(x+68,446,i ? tr(ru,"Click","Клик") : "PS",pressed ? BG : INK);
    }
    box(336,477,288,53,5,PANEL);
    text(480,503,small,ALIGN_CENTER,DIM,tr(ru,"Hold for black screen","Удержать для чёрного экрана"));
}
static void game(UI u) {
    bool ru = u.prefs.item[LANGUAGE] == RUSSIAN;
    for (int i = 0; i < 4; i++) game_zone(u,i);
    game_status(u,ru);
    int y=u.labels.slot ? 289 : 272;
    if (u.labels.slot) {
        shoulder_caption(&u.labels.game,LABEL_L,u.labels.swaps,12,195,u.b&16,ru);
        shoulder_caption(&u.labels.game,LABEL_R,u.labels.swaps,648,195,u.b&32,ru);
    }
    stick(92,y,46,u.a,u.a>>8);
    stick(868,y,46,u.a>>16,u.a>>24);
    buttons_view(u.b,232,728,y,false);
    const char *names[] = {zone_names[label_index(LABEL_L,u.labels.swaps)],"SELECT","START",
                           zone_names[label_index(LABEL_R,u.labels.swaps)]};
    const int mask[] = {16,256,512,32}, xs[] = {347,424,536,613}, ws[] = {46,90,90,46};
    for (int i = 0; i < 4; i++) {
        if (u.labels.slot && (i==0 || i==3)) continue;
        bool on = (u.b & mask[i]) != 0;
        box(xs[i]-ws[i]/2,370,ws[i],34,5,on ? GOLD : PANEL);
        text(xs[i],387,small,ALIGN_CENTER,on ? BG : DIM,names[i]);
    }
    if (u.prefs.ds) {
        ds_controls(u,ru);
    } else {
        box(360,213,240,118,8,PANEL);
        mid(480,255,tr(ru,"Black screen","Чёрный экран"),INK);
        text(480,289,small,ALIGN_CENTER,GOLD,tr(ru,"Hold here","Удержать здесь"));
        mid(480,449,"SELECT + START",INK);
        text(480,481,small,ALIGN_CENTER,DIM,tr(ru,"Tap for menu","Нажать для меню"));
        text(480,508,small,ALIGN_CENTER,DIM,tr(ru,"Hold to exit","Удержать для выхода"));
    }
}

static void link_icon(u32 color, int state) {
    // Console and host connected by a Bluetooth link.
    box(251,156,120,56,22,EDGE);
    box(253,158,116,52,20,BG);
    rect(277,164,68,40,LINE);
    rect(279,166,64,36,PANEL);
    mark(302,177,2,INK);
    rect(258,183,13,3,DIM);
    rect(263,178,3,13,DIM);
    dot(354,188,2,DIM);
    dot(360,181,2,DIM);
    box(591,146,112,68,5,EDGE);
    box(594,149,106,62,3,BG);
    rect(599,154,96,52,PANEL);
    rect(643,214,8,7,EDGE);
    rect(625,221,44,3,EDGE);
    for (int i = 0; i < 6; i++) {
        dot(386+10*i,184,2,color);
        dot(524+10*i,184,2,color);
    }
    if (state < 0) {
        box(477,162,7,31,3,color);
        dot(480,204,4,color);
    } else if (state > 0) {
        stroke(461,184,13,14,3,color);
        stroke(474,198,26,-29,3,color);
    } else {
        stroke(478,158,0,52,2,color);
        stroke(478,158,17,13,2,color);
        stroke(478,210,17,-13,2,color);
        stroke(495,171,-32,27,2,color);
        stroke(495,197,-32,-27,2,color);
    }
}
static const char *dial_error(bool ru, u32 rc) {
    if (rc == 0x802f0202u)
        return tr(ru,"No pairing found. Start a new search.","Vita не нашла пару. Запусти новый поиск.");
    if (rc == 0x802f0203u)
        return tr(ru,"The system blocked the connection to this PC.","Система не разрешила подключение к этому ПК.");
    if (rc == 4)
        return tr(ru,"PC could not open a gamepad channel.","ПК не смог открыть канал геймпада.");
    if (rc > 0 && rc < 65536)
        return tr(ru,"PC refused the gamepad channel. Check the profile.","ПК отклонил канал геймпада. Проверь профиль.");
    return tr(ru,"Turn on Bluetooth on your PC and press X to retry.","Включи Bluetooth на ПК и нажми X для повтора.");
}
static bool can_reconnect_ds4(const UI *u) {
    return u->prefs.ds && u->saved && u->rejoin && !u->ready &&
        (u->st&LINK) && !(u->st&(LIVE|PAUSED|EXPIRED|UNPLUGGED)) &&
        u->dial==D_FAILED && u->dial_code==4;
}
typedef struct {
    const char *heading,*hint;
    char sub[128];
    int icon,total,left;
    bool recovery;
} ConnectionInfo;
static ConnectionInfo describe_connection(UI u) {
    bool ru = u.prefs.item[LANGUAGE] == RUSSIAN;
    bool returning = (u.st & RETURNING) != 0;
    bool retry = (u.st & EXPIRED) != 0;
    bool failed = u.dial == D_FAILED;
    bool timer = false;
    int icon = 0;
    char code[48];
    const char *heading, *hint, *sub = "";
    bool recovery = u.err == LOCK_HELD && u.launch == 1;
    if (recovery) {
        icon = -1;
        heading = tr(ru,"Previous session interrupted","Прошлый сеанс прерван");
        hint = u.reset_error ?
            tr(ru,"Reset failed. Check the memory card and retry.","Сброс не удался. Проверь карту памяти и повтори.") :
            tr(ru,"CroPad will keep a backup of this session.","CroPad сохранит копию записи о сеансе.");
    } else if (u.err) {
        icon = -1;
        heading = tr(ru,"Finishing the previous connection","Завершение подключения");
        hint = startup_error(ru,u.err);
        snprintf(code,sizeof code,tr(ru,"Error  0x%08X","Код  0x%08X"),
                 (unsigned)(u.err == STORAGE_ERROR ? u.io.code : u.err));
        sub = code;
    } else if (u.launch) {
        heading = tr(ru,"Starting Bluetooth","Запуск Bluetooth");
        hint = tr(ru,"This may take a few seconds","Подожди несколько секунд");
    } else if (can_reconnect_ds4(&u)) {
        icon = -1;
        heading = tr(ru,"Bluetooth connected","Bluetooth подключён");
        hint = tr(ru,"DS4 is not ready. Reconnect this Vita to your PC.",
                     "DS4 не готов. Переподключи Vita к ПК.");
        sub = tr(ru,"X   Reconnect Vita","X   Переподключить Vita");
    } else if (!u.ready && (failed || (retry && u.rejoin))) {
        icon = -1;
        heading = u.st&LINK ? tr(ru,"Bluetooth connected","Bluetooth подключён") :
                  u.dial_code==4 ? tr(ru,"Gamepad not ready","Геймпад не готов") :
                  tr(ru,"Could not reach PC","Нет связи с ПК");
        hint = dial_error(ru,(u32)u.dial_code);
        snprintf(code,sizeof code,tr(ru,"X   Retry      /      %08X","X   Повторить      /      %08X"),
                 (unsigned)u.dial_code);
        sub = code;
    } else if (retry) {
        icon = -1;
        heading = u.st & UNPLUGGED ? tr(ru,"Pairing cancelled","Сопряжение отменено") :
            u.st & TX_LOST ? tr(ru,"Transmission interrupted","Передача прервалась") :
            tr(ru,"Search ended","Поиск завершён");
        hint = tr(ru,"Press X to search again","Нажми X для нового поиска");
    } else if (u.st & PAUSED) {
        heading = tr(ru,"Paused","Пауза");
        hint = tr(ru,"Resume the connected device","Возобнови работу подключённого устройства");
    } else if (u.ready && u.rejoin && !failed) {
        icon = 1;
        heading = tr(ru,"My PC","Мой ПК");
        hint = tr(ru,"Connected. Release all buttons.","Связь установлена. Отпусти кнопки.");
    } else if (u.ready) {
        icon = 1;
        heading = returning ? tr(ru,"Reconnected","Связь восстановлена") : tr(ru,"Gamepad ready","Геймпад готов");
        hint = returning ? tr(ru,"Press and release X to play","Нажми и отпусти X, чтобы начать игру") :
            tr(ru,"Press X to remember this PC and play","Нажми X, чтобы запомнить ПК и начать игру");
        sub = tr(ru,"Only confirm your own device","Подтверждай только своё устройство");
    } else if (u.rejoin) {
        heading = u.st&LINK ? tr(ru,"Bluetooth connected","Bluetooth подключён") : tr(ru,"My PC","Мой ПК");
        hint = u.dial == D_HOST ? tr(ru,"Waiting for the PC to connect to DS4","Жду, пока ПК подключит DS4") :
            u.dial == D_RETRY ? tr(ru,"Gamepad channel busy. Retrying automatically.","Канал занят. Повторяю автоматически.") :
            u.dial == D_ECHO ? tr(ru,"Checking the connection","Проверяю соединение с ПК") :
            u.dial == D_CTRL ? tr(ru,"Opening control channel","Открываю канал управления") :
            u.dial == D_INTR ? tr(ru,"Opening input channel","Открываю канал ввода") :
            tr(ru,"Connecting to saved PC","Подключаюсь к сохранённому ПК");
        timer = true;
    } else if (returning) {
        heading = tr(ru,"Connection lost","Связь прервалась");
        hint = u.st & LINK ? tr(ru,"Press X to reopen gamepad channels","Нажми X, чтобы открыть каналы геймпада") :
            tr(ru,"Press X to reconnect to the previous PC","Нажми X для подключения к прежнему ПК");
        timer = true;
    } else if (u.scan < 0) {
        icon = -1;
        heading = tr(ru,"Vita is not discoverable","Vita не видна");
        hint = tr(ru,"Check Bluetooth settings","Проверь настройки Bluetooth");
    } else if (u.st & LINK) {
        heading = tr(ru,"Connecting","Подключение");
        hint = tr(ru,"Bluetooth connected. Waiting for gamepad.","Bluetooth подключён. Жду готовности геймпада.");
        timer = true;
    } else {
        heading = "PlayStation Vita";
        hint = tr(ru,"Select PlayStation Vita in your device's Bluetooth list","Выбери консоль в списке Bluetooth на своём устройстве");
        timer = true;
    }

    ConnectionInfo info={.heading=heading,.hint=hint,.icon=icon,.recovery=recovery};
    if(timer) {
        info.total=u.rejoin ? DIAL_SEC : returning ? RETURN_SEC : SEARCH_SEC;
        info.left=u.remaining<0 ? 0 : u.remaining>info.total ? info.total : u.remaining;
        snprintf(info.sub,sizeof info.sub,tr(ru,"%d sec left","Осталось  %d с"),info.left);
    } else snprintf(info.sub,sizeof info.sub,"%s",sub);
    return info;
}
static void connection(UI u) {
    header(u);
    bool ru=u.prefs.item[LANGUAGE]==RUSSIAN;
    ConnectionInfo info=describe_connection(u);
    int icon=info.icon;
    const char *heading=info.heading,*hint=info.hint;
    u32 tint = icon < 0 ? WARN : GOLD;
    link_icon(tint,icon);
    text(480,277,title,ALIGN_CENTER,INK,heading);
    mid(480,323,hint,icon ? tint : INK);
    if (info.recovery) {
        const char *action = tr(ru,"Hold X for 2 seconds to reset the session",
                                  "Удерживай X 2 секунды, чтобы сбросить сеанс");
        mid(480,380,action,GOLD);
        text(480,417,small,ALIGN_CENTER,DIM,
             tr(ru,"Your settings and saved PC will stay intact.","Настройки и сохранённый ПК останутся на месте."));
    } else if (info.total) {
        int left=info.left,total=info.total;
        rect(310,379,340,4,LINE);
        rect(310,379,left*340/total,4,tint);
        text(480,409,small,ALIGN_CENTER,DIM,info.sub);
    } else mid(480,387,info.sub,DIM);
    rect(30,481,900,1,LINE);
    if (!u.launch && !u.err) {
        face(40,509,3,8,INK,BG);
        text(62,509,small,ALIGN_LEFT,INK,tr(ru,"New search","Новый поиск"));
        face(213,509,0,8,INK,BG);
        text(235,509,small,ALIGN_LEFT,INK,tr(ru,"Back","Назад"));
        exit_hint(ru ? 415 : 535,ru,true);
    } else {
        if(u.err && !info.recovery)
            text(40,509,small,ALIGN_LEFT,INK,tr(ru,"X   Check again","X   Проверить ещё раз"));
        exit_hint(ru ? 573 : 661,ru,false);
    }
}
static void draw(UI u) {
    rect(0,0,960,544,BG);
    if (!u.err && (u.launch == 1 || u.menu)) settings_view(u);
    else if (!u.err && !u.launch && (u.st & LIVE)) game(u);
    else connection(u);
    if (u.hold) rect(0,538,960*(u.hold > 100 ? 100 : u.hold)/100,6,WARN);
}
