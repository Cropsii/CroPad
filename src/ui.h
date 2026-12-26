// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdio.h>
#include "pad.h"
#include "version.h"
#include "file_issue.h"
#include <string.h>
#include "../assets/font.inc"
static u32 screen[544][960];
#define RGB(c) (0xff000000u | ((c & 255u) << 16) | (c & 0xff00u) | ((c >> 16) & 255u))
#define BG RGB(0x091421)
#define PANEL RGB(0x122338)
#define LINE RGB(0x304660)
#define INK RGB(0xe5f0ff)
#define DIM RGB(0x9ab2cf)
#define MINT RGB(0x64efce)
#define WARN RGB(0xffbb75)
static void rect(int x, int y, int w, int h, u32 c) {
    if (x < 0 || y < 0 || x + w > 960 || y + h > 544)
        return;
    for (int i = y; i < y + h; i++)
        for (int j = x; j < x + w; j++)
            screen[i][j] = c;
}
static void dot(int x, int y, int r, u32 c) {
    for (int i = -r; i <= r; i++)
        for (int j = -r; j <= r; j++)
            if (i * i + j * j <= r * r)
                screen[y + i][x + j] = c;
}
static int glyph(const char **s) {
    unsigned k = (unsigned char)*(*s)++;
    if (k >= 192 && k < 224 && **s)
        k = ((k & 31) << 6) | (*(*s)++ & 63);
    if (k >= 1040 && k <= 1103)
        return 95 + k - 1040;
    if (k == 1025 || k == 1105)
        return k == 1025 ? 159 : 160;
    return k >= 32 && k <= 126 ? k - 32 : 31;
}
static void label(int x, int y, const char *str, u32 c, int scale, int center) {
    if (center) {
        const char *q = str;
        int w = 0;
        while (*q)
            w += glyphs[glyph(&q)][0] * scale;
        x -= w / 2;
    }
    while (*str) {
        const u8 *g = glyphs[glyph(&str)];
        for (int i = 0; i < 24; i++)
            for (int j = 0; j < 24; j++) {
                int a = g[1 + i * 24 + j];
                if (!a)
                    continue;
                int u = x + j * scale, v = y + i * scale;
                if (u < 0 || v < 0 || u + scale > 960 || v + scale > 544)
                    continue;
                u32 b = screen[v][u], out = 0xff000000;
                for (int z = 0; z < 24; z += 8)
                    out |= (u32)((((c >> z) & 255) * a + ((b >> z) & 255) * (255 - a)) / 255) << z;
                rect(u, v, scale, scale, out);
            }
        x += g[0] * scale;
    }
}
#define left(x, y, t, col) label(x, y, t, col, 1, 0)
#define mid(x, y, t, col) label(x, y, t, col, 1, 1)
#include "settings.h"
#include "sampling.h"
#define TEAL RGB(0x123e40)
#define VIOLET RGB(0xbdaaff)
#define LILAC RGB(0x29294a)
typedef struct {
    int launch,st,err,scan,tx,counts,battery,ready,remaining;
    u32 b,a,hold,fw,nid,actual_fw;
    FileIssue io;
    Prefs prefs;
    Rates rates;
    u32 finger[2],feedback;
    bool sensor_error,saved,rejoin;
    int dial,dial_code;
    int row;
    bool menu,no_front,no_back,record_error;
} UI;
static void box(int x,int y,int w,int h,int r,u32 c){
    rect(x+r,y,w-2*r,h,c);rect(x,y+r,w,h-2*r,c);
    dot(x+r,y+r,r,c);dot(x+w-r-1,y+r,r,c);
    dot(x+r,y+h-r-1,r,c);dot(x+w-r-1,y+h-r-1,r,c);
}
static void stick(int x,int y,u8 a,u8 b){
    dot(x,y,38,LINE);dot(x,y,36,BG);
    rect(x-33,y,67,1,LINE);rect(x,y-33,1,67,LINE);
    dot(x+((int)a-128)*24/128,y+((int)b-128)*24/128,10,
        a==128&&b==128?DIM:MINT);
}
static const char *names[]={"L2","R2","L3","R3","Мёртвая зона","Гасить через","Режим экрана","Частота опроса"};
static const char *sides[]={"Сзади","Экран","Обе","Выкл."};
static const char *value(Prefs p,int i){
    static const char *dead[]={"0%","5%","9%","14%","19%"};
    static const char *time[]={"Вручную","15 сек","30 сек","60 сек"};
    static const char *rate[]={"500 Гц","250 Гц","125 Гц"};
    int n=p.item[i];
    if(i==RATE)return rate[n];
    return i<4?sides[n]:i==DEAD?dead[n]:i==TIMER?time[n]:n?"Чёрный фон":"Отключение";
}
static void header(UI u){
    char text[36];
    box(28,21,49,42,12,MINT);
    rect(35,40,16,5,BG);rect(41,34,5,17,BG);
    dot(60,46,3,BG);dot(67,38,3,BG);
    label(92,16,"CroPad",INK,2,0);
    left(252,31,CROPAD_VERSION,DIM);
    if(!u.err){
        bool select=u.launch==1&&!u.menu;
        box(345,22,214,40,12,u.prefs.ds?LILAC:TEAL);
        mid(452,30,select?(u.prefs.ds?"R   Профиль   DS4":"R   Профиль   HID"):
            u.prefs.ds?"DualShock 4":"Bluetooth HID",u.prefs.ds?VIOLET:MINT);
        if(u.prefs.ds && (select||u.menu))
            mid(680,30,u.prefs.gyro?"L   Гиро   Вкл.":"L   Гиро   Выкл.",u.prefs.gyro?MINT:DIM);
    }
    if(u.battery>=0&&u.battery<=100){
        snprintf(text,sizeof text,"%d%%",u.battery);
        mid(835,30,text,INK);
        box(880,32,45,21,5,LINE);rect(926,38,4,9,LINE);
        rect(884,36,37*u.battery/100,13,u.battery<16?WARN:MINT);
    }
    rect(28,82,904,1,LINE);
}
static void tile(UI u,int i,int x,int y,int w,int h,bool big){
    int mode=u.prefs.item[i];
    bool pressed=(u.b&masks[i])!=0;
    u32 tint=mode==FRONT?VIOLET:mode==NONE?DIM:MINT;
    u32 bg=mode==FRONT?LILAC:mode==NONE?PANEL:TEAL;
    box(x,y,w,h,16,pressed?tint:bg);
    label(x+w/2,y+h/2-(big?39:28),names[i],pressed?BG:mode==NONE?DIM:INK,big?2:1,1);
    mid(x+w/2,y+h/2+(big?15:0),sides[mode],pressed?BG:tint);
}
static void settings_view(UI u){
    header(u);
    left(30,99,"УПРАВЛЕНИЕ",DIM);
    left(510,99,"ПРОВЕРКА КНОПОК",DIM);
    for(int i=0;i<NROWS;i++){
        int y=132+i*41;
        bool active=i==u.row;
        box(28,y,448,38,9,active?MINT:PANEL);
        left(46,y+7,names[i],active?BG:INK);
        mid(345,y+7,value(u.prefs,i),active?BG:DIM);
        if(active){mid(245,y+7,"<",BG);mid(452,y+7,">",BG);}
    }
    for(int i=0;i<4;i++)tile(u,i,512+(i%2)*216,134+(i/2)*177,204,77,false);
    stick(614,261,u.a,u.a>>8);stick(830,261,u.a>>16,u.a>>24);
    mid(722,402,u.menu?"START    Вернуться":u.saved?"START    Мой ПК":"START    Подключить",MINT);
    mid(722,431,u.no_front?"Экран недоступен":u.no_back?"Задняя панель недоступна":
        u.record_error?"Настройки не сохранены":u.menu?"Треугольник    Отключить":u.saved?"Удержи треугольник, чтобы забыть ПК":"Крестовина    Изменить",
        u.record_error||u.no_front||u.no_back?WARN:DIM);
    left(30,494,!u.menu?"Квадрат    Сброс настроек":
        (u.st&LIVE)?"Ввод приостановлен":(u.st&EXPIRED)?"Поиск завершён":
        (u.st&RETURNING)?"Жду прежнее устройство":u.ready?"Геймпад готов":"Идёт подключение",DIM);
    left(541,494,"SELECT + START    Удержи для выхода",DIM);
}
static void controls(UI u){
    const int dx[]={0,38,0,-38},dy[]={-38,0,38,0},bits[]={8,2,1,4};
    const u32 colors[]={MINT,RGB(0xff9798),RGB(0x84bfff),VIOLET};
    int hat=(u.b>>16)&15;
    for(int i=0;i<4;i++){
        bool on=hat<8 && ((hat+9-2*i)%8)<3;
        int x=238+dx[i], y=272+dy[i];
        box(x-16,y-16,33,33,7,on?MINT:PANEL);
        for(int k=0;k<8;k++){
            int shift=4-k;
            if(i%2)rect(x+shift*(i==1?1:-1),y-k,2,2*k+1,on?BG:DIM);
            else rect(x-k,y+shift*(i==2?1:-1),2*k+1,2,on?BG:DIM);
        }
        x=722+dx[i];
        on=!!(u.b&bits[i]);
        u32 bg=on?colors[i]:PANEL,fg=on?BG:colors[i];
        dot(x,y,18,bg);
        if(i==0){
            for(int j=0;j<15;++j){
                rect(x-1-j/2,y-8+j,3,1,fg);
                rect(x-1+j/2,y-8+j,3,1,fg);
            }
            rect(x-8,y+5,17,2,fg);
        }else if(i==1){
            dot(x,y,9,fg);dot(x,y,6,bg);
        }else if(i==2){
            for(int j=-6;j<=6;j++){
                dot(x+j,y+j,1,fg);dot(x-j,y+j,1,fg);
            }
        }else{
            rect(x-7,y-7,15,15,fg);rect(x-5,y-5,11,11,bg);
        }
    }
    const char *names[]={"L1","SELECT","START","R1"};
    int mask[]={16,256,512,32},xs[]={347,424,533,613},ws[]={48,94,96,48};
    for(int i=0;i<4;i++){
        bool on=!!(u.b&mask[i]);
        box(xs[i]-ws[i]/2,370,ws[i],34,10,on?MINT:PANEL);
        mid(xs[i],375,names[i],on?BG:DIM);
    }
}
static void game(UI u){
    char text[56];
    for(int i=0;i<4;i++)tile(u,i,16+(i%2)*640,14+(i/2)*341,288,175,true);
    label(480,38,"CroPad",INK,2,1);
    const char *profile=!u.prefs.ds?"Bluetooth":u.feedback&0x1000000?"DS4   Полный":"DS4   Базовый";
    snprintf(text,sizeof text,"%s    /    %d%%",profile,u.battery);
    mid(480,95,text,u.battery<16?WARN:MINT);
    if(u.st&PAUSED)mid(480,148,"Пауза",WARN);
    else if(!u.rates.valid){
        snprintf(text,sizeof text,"Опрос    %s",value(u.prefs,RATE));
        mid(480,148,text,DIM);
    }else{
        snprintf(text,sizeof text,"Опрос  %u Гц",u.rates.reads);
        mid(480,131,text,INK);
        if(u.rates.stamps)
            snprintf(text,sizeof text,"Новых  %u/с    HID  %u/с",u.rates.fresh,u.rates.sent);
        else snprintf(text,sizeof text,"HID  %u/с",u.rates.sent);
        mid(480,163,text,DIM);
    }
    stick(96,272,u.a,u.a>>8);stick(864,272,u.a>>16,u.a>>24);
    if(u.prefs.ds){
        box(326,195,308,148,18,PANEL);
        u32 light=u.feedback&0xffffff;
        box(380,204,200,6,3,light?RGB(light):LINE);
        mid(480,237,"Тачпад",INK);
        mid(480,273,u.sensor_error?"Датчик недоступен":
            !(u.feedback&0x1000000)?"Жду запрос от ПК":
            u.prefs.gyro?"Гироскоп включён":"Два касания",u.sensor_error?WARN:DIM);
        for(int i=0;i<2;i++){
            Ds4Touch q=unpack_touch(u.finger[i]);
            if(q.active)dot(334+q.x*291/1919,205+q.y*127/941,8,i?VIOLET:MINT);
        }
        bool ps=u.finger[0]&SOFT_PS, click=u.finger[0]&SOFT_CLICK;
        box(328,425,136,42,10,ps?MINT:TEAL);
        box(496,425,136,42,10,click?VIOLET:LILAC);
        mid(396,434,"PS",ps?BG:MINT);mid(564,434,"Клик",click?BG:VIOLET);
        box(336,477,288,53,12,PANEL);
        mid(480,491,"Удержи для гашения",DIM);
        controls(u);
        return;
    }
    box(360,215,240,114,22,PANEL);
    mid(480,244,"Погасить экран",MINT);
    mid(480,276,"Удержи здесь",DIM);
    controls(u);
    mid(480,433,"SELECT + START",INK);
    mid(480,462,"Коротко    Меню",DIM);
    mid(480,490,"Удержать    Выход",DIM);
}
static void icon_line(int ax,int ay,int bx,int by,u32 col){
    int dx=bx-ax,dy=by-ay;
    int count=(dx<0?-dx:dx)+(dy<0?-dy:dy);
    if(!count)return;
    for(int i=0;i<=count;i++)dot(ax+dx*i/count,ay+dy*i/count,3,col);
}
static void link_icon(u32 col,int mode){
    int x=480,y=166;
    dot(x,y,54,PANEL);
    dot(x,y,43,BG);
    if(mode<0){
        box(x-3,y-21,7,28,3,col);
        dot(x,y+17,4,col);
    }else if(mode>0){
        icon_line(x-20,y-1,x-5,y+14,col);
        icon_line(x-5,y+14,x+21,y-14,col);
    }else{
        icon_line(x-2,y-26,x-2,y+26,col);
        icon_line(x-2,y-26,x+15,y-13,col);
        icon_line(x-2,y+26,x+15,y+13,col);
        icon_line(x+15,y-13,x-17,y+14,col);
        icon_line(x+15,y+13,x-17,y-14,col);
    }
}
static void connection(UI u){
    header(u);
    char code[92],clock_text[40];
    const char *title,*hint,*sub="";
    bool returning=(u.st&RETURNING)!=0;
    bool retry=(u.st&EXPIRED)!=0;
    bool timer=false;
    u32 tint=returning?VIOLET:MINT;
    int icon=0;
    if(u.err){
        tint=WARN;icon=-1;
        title="Подключение остановлено";
        hint=u.err==-102?"Включи Bluetooth в настройках Vita.":
             u.err==LOCK_HELD?"Прошлый сеанс прерван. Сохрани журнал.":
             u.err==STORAGE_ERROR?"Проверь место на карте памяти.":
             u.err==-105?"Нужна прошивка 3.65.":
             u.err==-117?"Драйвер занят. Перезагрузи консоль.":
             u.err==-120?"Версия драйвера устарела. Перезагрузи Vita.":
             "Сохрани журнал CroPad перед повторным запуском.";
        snprintf(code,sizeof code,"Код  0x%08X",(unsigned)(u.err==STORAGE_ERROR?u.io.code:u.err));
        sub=code;
    }else if(u.launch){
        title="Запуск Bluetooth";hint="Подожди несколько секунд";
    }else if((retry || u.dial==D_FAILED) && !u.ready && (u.rejoin || u.dial==D_FAILED)){
        icon=-1;tint=WARN;
        title="Нет связи с ПК";
        u32 rc=(u32)u.dial_code;
        hint=rc==0x802f0202u?"Vita не нашла пару. Запусти новый поиск.":
             rc==0x802f0203u?"Система не разрешила подключение к этому ПК.":
             rc==4u?"Канал занят. Подожди и нажми X.":
             rc>0 && rc<65536?"ПК отклонил канал геймпада. Проверь профиль.":
             "Включи Bluetooth на ПК и нажми X для повтора.";
        snprintf(code,sizeof code,"X    Повторить       Квадрат    Новый поиск       %08X",rc);
        sub=code;
    }else if(retry){
        icon=-1;tint=WARN;
        title=(u.st&UNPLUGGED)?"Сопряжение отменено":
              (u.st&TX_LOST)?"Передача прервалась":"Поиск завершён";
        hint="Нажми X для нового поиска";
        sub="Нажми треугольник, чтобы вернуться в настройки";
    }else if(u.st&PAUSED){
        title="Пауза";hint="Возобнови работу подключённого устройства";
    }else if(u.ready && u.rejoin && u.dial!=D_FAILED){
        icon=1;title="Мой ПК";hint="Связь установлена. Отпусти кнопки.";
    }else if(u.ready){
        icon=1;tint=MINT;
        title=returning?"Связь восстановлена":"Геймпад готов";
        hint=returning?"Нажми и отпусти X, чтобы начать игру":"X    Запомнить ПК и начать игру";
        sub="Подтверждай только своё устройство";
    }else if(u.rejoin){
        title="Мой ПК";
        hint=u.dial==D_ECHO?"Проверяю соединение с ПК":
             u.dial==D_CTRL?"Открываю канал управления":
             u.dial==D_INTR?"Открываю канал ввода":"Подключаюсь к сохранённому ПК";
        timer=true;
    }else if(returning){
        title="Связь прервалась";
        hint=(u.st&LINK)?"X    Заново открыть каналы геймпада":"X    Подключиться к прежнему ПК";
        timer=true;
    }else if(u.scan<0){
        title="Vita не видна";hint="Проверь настройки Bluetooth";
    }else if(u.st&LINK){
        title="Подключение";
        hint="Bluetooth подключён. Жду готовности геймпада";
        timer=true;
    }else{
        title="PlayStation Vita";hint="Выбери консоль в списке Bluetooth на своём устройстве";
        timer=true;
    }
    link_icon(tint,icon);
    label(480,237,title,INK,2,1);
    mid(480,304,hint,tint);
    if(timer){
        int total=u.rejoin?DIAL_SEC:returning?RETURN_SEC:SEARCH_SEC;
        int left_sec=u.remaining<0?0:u.remaining>total?total:u.remaining;
        snprintf(clock_text,sizeof clock_text,"Осталось  %d с",left_sec);
        mid(480,356,clock_text,DIM);
        box(310,393,340,6,2,LINE);
        rect(310,393,left_sec*340/total,6,tint);
    }else mid(480,357,sub,DIM);
    if(!u.launch&&!u.err&&!retry&&u.dial!=D_FAILED){
        mid(480,436,"Квадрат    Новый поиск         Треугольник    Назад",INK);
    }
    rect(28,480,904,1,LINE);
    mid(480,500,u.launch||u.err?"SELECT + START    Удержи для выхода":"SELECT + START    Меню    /    Удержи для выхода",DIM);
}
static void draw(UI u){
    rect(0,0,960,544,BG);
    if(!u.err&&(u.launch==1||u.menu))settings_view(u);
    else if(!u.err&&!u.launch&&(u.st&LIVE))game(u);
    else connection(u);
    if(u.hold)rect(0,538,(int)(960*(u.hold>100?100:u.hold)/100),6,WARN);
}
