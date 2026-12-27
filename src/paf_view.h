// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "paf_api.h"
#include "ui.h"
#include "paf_outline.h"
#include "paf_backdrop.h"

_Static_assert((int)NROWS<=MAX_ROWS && (int)LABEL_BUTTONS<MAX_ROWS,"PAF list capacity");
_Static_assert(W_map5-W_map0+1==LABEL_BUTTONS,"PAF control map");
_Static_assert(W_mapIcon5-W_mapIcon0+1==LABEL_BUTTONS,"PAF map symbols");
_Static_assert(ICON_PAGE==24 && W_cell23-W_cell0==46,"PAF icon grid");

// Profiles is the last focus target in the left column, outside the list.
enum { PROFILE_ROW=NROWS };

static int page_for(const UI *u) {
    if (!u->err && (u->menu || u->launch==1)) {
        if (u->coloring) return PAGE_COLORS;
        if (!u->labels.open) return PAGE_SETTINGS;
        if (u->labels.typing) return PAGE_TEXT;
        return u->labels.picking ? PAGE_ICONS : PAGE_EDITOR;
    }
    return !u->launch && !u->err && (u->st&LIVE) ? PAGE_PLAY : PAGE_LINK;
}

static int native_art(int id,int icon) {
    static int last[W_COUNT];
    if (last[id]!=icon+1) {
        rect(0,0,32,32,0);
        if (icon) hint_icon(16,16,icon,INK,0);
        if(!native_image(id,32,32,icon ? screen[0] : NULL)){
            last[id]=0;
            return -1;
        }
        last[id]=icon+1;
    }
    return icon ? id : -1;
}

static void native_menu(const UI *u,bool ru) {
    const LabelView *v=&u->labels;
    char s[160];
    int row=v->open ? (int)v->row-1 : u->row<4 ? u->row : -1;
    static u32 last_buttons,last_axes;
    static bool drawn;
    if(!drawn || ((last_buttons^u->b)&15)) {
        face_keys(u->b);
        native_image(W_facekeys,112,32,screen[0]);
    }
    if(!drawn || last_buttons!=u->b || last_axes!=u->a) {
        vita_outline(u);
        native_image(W_diagram,448,192,screen[0]);
        drawn=true;
        last_buttons=u->b;
        last_axes=u->a;
    }
    int symbols[LABEL_BUTTONS];
    for(int i=0;i<LABEL_BUTTONS;i++) {
        bool selected=i==row || (!v->open && u->row==LAYOUT && i>=LABEL_L);
        u32 mask=i<4 ? masks[i] : 16u<<(i-LABEL_L);
        native_text(W_map0+i,label_button(i,v->swaps));
        int icon=v->slot ? v->game.icon[label_index(i,v->swaps)] : 0;
        symbols[i]=native_art(W_mapIcon0+i,icon);
        native_mapping(W_map0+i,selected,!!(u->b&mask));
    }
    native_text(W_palette,v->open ? NULL : tr(ru,"SELECT Color","SELECT Цвет"));
    bool profiles=!v->open && u->row==PROFILE_ROW;
    native_pressed(W_footer0,profiles);
    if (v->open) {
        native_text(W_heading,tr(ru,"Game profiles","Профили игр"));
        snprintf(s,sizeof s,"%s     %u / %d",slot_name(v,ru),v->slot,GAME_SLOTS);
        native_text(W_meta,NULL);
        native_text(W_gameMeta,v->slot ? s : slot_name(v,ru));
        native_row(0,tr(ru,"Game","Игра"),v->slot ? slot_name(v,ru) : tr(ru,"Enable labels","Включить подписи"),-1);
        if (v->slot) for (int i=0;i<LABEL_BUTTONS;i++) {
            int k=label_index(i,v->swaps);
            const char *caption=action_text(&v->game,k,ru);
            native_row(i+1,label_button(i,v->swaps),*caption ? caption : symbols[i]>=0 ? "" : "—",symbols[i]);
        }
        native_list(v->slot ? LABEL_BUTTONS+1 : 1,v->row);
        native_text(W_hint,row>=0 ? tr(ru,"Left / right   Icon","Влево / вправо   Значок") :
                                    tr(ru,"L / R   Choose game","L / R   Выбор игры"));
        const char *detail=value(u->prefs,LAYOUT,v->swaps);
        if (row>=0) {
            int icon=v->game.icon[label_index(row,v->swaps)];
            IconEntry entry=icon_grid[icon_cell(icon)];
            detail=icon ? (ru ? entry.ru : entry.en) : tr(ru,"No icon","Без значка");
        }
        native_text(W_detail,detail);
        native_text(W_extra,tr(ru,"L  Prev","L  Назад"));
        native_text(W_aux,tr(ru,"R  Next","R  Вперёд"));
        native_text(W_footer0,tr(ru,"○  Back","○  Назад"));
        native_text(W_footer1,tr(ru,"△  Swap L/R","△  Кнопки L/R"));
        native_text(W_confirm,v->slot ? tr(ru,"×  Edit","×  Изменить") : tr(ru,"×  Enable","×  Включить"));
        native_text(W_start,NULL);
        native_text(W_footer2,row>=0 ? tr(ru,"Icon","Значок") : NULL);
        return;
    }
    native_text(W_gameMeta,NULL);
    snprintf(s,sizeof s,"%s     %d%%",u->prefs.ds ? "DS4" : "HID",u->battery);
    native_text(W_meta,s);
    snprintf(s,sizeof s,"CroPad    %s",tr(ru,"Settings","Настройки"));
    native_text(W_heading,s);
    for (int i=0;i<NROWS;i++) {
        const char *name=i<4 ? zone_names[label_index(i,v->swaps)] : row_name(ru,i);
        native_row(i,name,value(u->prefs,i,v->swaps),-1);
    }
    native_list(NROWS,profiles ? -1 : u->row);
    native_text(W_hint,u->record_error ? tr(ru,"Save failed","Ошибка сохранения") :
        u->notice==-102 ? tr(ru,"Bluetooth unavailable","Bluetooth недоступен") :
        u->notice ? tr(ru,"Connection paused","Подключение прервано") :
        u->no_front ? tr(ru,"Touchscreen unavailable","Экран не отвечает") :
        u->no_back ? tr(ru,"Rear panel unavailable","Задняя панель недоступна") :
        profiles ? tr(ru,"Game profiles","Профили игр") :
        u->row==THEME ? tr(ru,"Applies on next launch","После перезапуска") :
        u->menu ? tr(ru,"Input paused","Ввод приостановлен") :
        u->row<4 ? (u->row==0 ? tr(ru,"Top left","Слева вверху") :
                    u->row==1 ? tr(ru,"Top right","Справа вверху") :
                    u->row==2 ? tr(ru,"Bottom left","Слева внизу") :
                                tr(ru,"Bottom right","Справа внизу")) :
        v->slot ? slot_name(v,ru) : tr(ru,"Input test","Проверка кнопок"));
    native_text(W_detail,u->notice ? startup_error(ru,u->notice) :
        profiles ? (v->slot ? slot_name(v,ru) : tr(ru,"Labels and L / R layout","Подписи и раскладка L / R")) :
        u->menu ? tr(ru,"△   Disconnect","△   Отключить") :
        u->saved ? tr(ru,"Hold △ to forget PC","Удерживай △, чтобы забыть ПК") :
                   tr(ru,"Tap again to change","Нажми ещё раз для смены"));
    native_text(W_extra,u->menu ? NULL : u->prefs.ds ? "R   DS4" : "R   HID");
    native_text(W_aux,!u->prefs.ds ? NULL : u->prefs.gyro ? tr(ru,"L   Gyro on","L   Гиро вкл.") :
                                                            tr(ru,"L   Gyro off","L   Гиро выкл."));
    native_text(W_footer0,profiles ? tr(ru,">  Profiles",">  Профили") : tr(ru,"○  Profiles","○  Профили"));
    native_text(W_footer1,tr(ru,"□  Reset","□  Сброс"));
    native_text(W_confirm,profiles ? tr(ru,"×  Open","×  Открыть") :
                                   tr(ru,"×  Change","×  Изменить"));
    native_text(W_start,"START");
    native_text(W_footer2,u->menu ? tr(ru,"Resume","Вернуться") :
        u->notice ? tr(ru,"Retry","Повторить") :
        u->saved ? tr(ru,"My PC","Мой ПК") : tr(ru,"Connect","Подключить"));
}

_Static_assert(W_swatch11-W_swatch0==3*(WAVE_COLORS-1),"Wave swatches");
static void native_colors(const UI *u,bool ru) {
    static bool ready;
    int index=u->draft_color&~WAVE_STILL;
    native_text(W_colorTitle,tr(ru,"Wave color","Цвет волн"));
    native_text(W_colorName,ru ? wave_colors[index].ru : wave_colors[index].en);
    for(int i=0;i<WAVE_COLORS;i++){
        if(!ready){
            Wave sample={0};
            wave_step(&sample,(WaveInput){.visible=true,.choice=i},0);
            wave_paint(&sample,96,32);
            native_image(W_sample0+3*i,96,32,screen[0]);
        }
        native_pressed(W_swatch0+3*i,i==index);
        native_text(W_mark0+3*i,i==index ? ">" : NULL);
    }
    ready=true;
    native_text(W_dismiss,tr(ru,"○  Cancel","○  Отмена"));
    native_text(W_motion,u->draft_color&WAVE_STILL ? tr(ru,"□  Motion off","□  Движение выкл.") :
                                                     tr(ru,"□  Motion on","□  Движение вкл."));
    native_text(W_apply,tr(ru,"×  Apply","×  Применить"));
}

static void native_icons(const LabelView *v,bool ru) {
    int page=v->cursor/ICON_PAGE;
    char s[128];
    snprintf(s,sizeof s,"%s     %s     %d / %d",label_button(v->row-1,v->swaps),
             icon_group(page,ru),page+1,ICON_PAGES);
    native_text(W_group,s);
    for (int i=0;i<ICON_PAGE;i++) {
        native_art(W_art0+i*2,icon_grid[page*ICON_PAGE+i].id);
        native_pressed(W_cell0+i*2,i==v->cursor%ICON_PAGE);
    }
    native_text(W_caption,ru ? icon_grid[v->cursor].ru : icon_grid[v->cursor].en);
    native_text(W_pick0,tr(ru,"○  Cancel","○  Отмена"));
    native_text(W_pick1,tr(ru,"L  Prev","L  Назад"));
    native_text(W_pick2,tr(ru,"R  Next","R  Вперёд"));
    native_text(W_pick3,tr(ru,"□  Remove","□  Убрать"));
}

_Static_assert(W_shoulder1-W_shoulder0==4 && W_ability1-W_ability0==4,"Shoulder widget order");
_Static_assert(W_zone3-W_zone0==12 && W_symbol3-W_symbol0==12,"Game zone widget order");
static void native_game(const UI *u,bool ru) {
    const LabelView *v=&u->labels;
    char s[128];
    for (int i=0;i<LABEL_BUTTONS;i++) {
        int k=label_index(i,v->swaps);
        const char *action=v->slot ? action_text(&v->game,k,ru) : "";
        int icon=v->slot ? v->game.icon[k] : 0;
        if (i<4) {
            native_pressed(W_zone0+4*i,u->b&masks[i]);
            native_text(W_key0+4*i,zone_names[k]);
            native_art(W_symbol0+4*i,icon);
            native_text(W_action0+4*i,*action ? action : value(u->prefs,i,v->swaps));
        } else {
            int side=i-LABEL_L;
            int offset=4*side;
            bool shown=native_art(W_badge0+offset,icon)>=0;
            snprintf(s,sizeof s,"%s%s",u->b&(16<<side) ? "● " : "",zone_names[k]);
            native_text(W_shoulder0+offset,shown ? s : NULL);
            native_text(W_plain0+offset,shown ? NULL : s);
            native_text(W_ability0+offset,*action ? action : NULL);
        }
    }
    bool ds=u->prefs.ds;
    snprintf(s,sizeof s,"%s    %d%%",ds ? (u->feedback&0x1000000 ? "DS4 Full" : "DS4 Basic") : "HID",u->battery);
    native_text(W_stat0,s);
    snprintf(s,sizeof s,tr(ru,"%u Hz","%u Гц"),(unsigned)u->rates.reads);
    native_text(W_stat1,u->st&PAUSED ? tr(ru,"Paused","Пауза") :
        u->rates.valid ? s : value(u->prefs,RATE,v->swaps));
    snprintf(s,sizeof s,"%u/s    HID %u/s",(unsigned)u->rates.fresh,(unsigned)u->rates.sent);
    native_text(W_stat2,u->rates.valid ? s : slot_name(v,ru));
    native_text(W_stat3,u->b&256 ? "● SELECT" : u->b&512 ? "● START" : "SELECT + START");
    native_text(W_touchpad,ds ? tr(ru,"Touchpad","Тачпад") : tr(ru,"Hold to blank","Чёрный экран"));
    native_text(W_sensor,!ds ? NULL : u->sensor_error ? tr(ru,"Sensor error","Ошибка датчика") :
        u->prefs.gyro ? tr(ru,"Gyro on","Гиро вкл.") : tr(ru,"Two fingers","Два касания"));
    native_text(W_ps,ds ? "PS" : NULL);
    native_text(W_click,ds ? tr(ru,"Click","Клик") : NULL);
    native_pressed(W_ps,u->finger[0]&SOFT_PS);
    native_pressed(W_click,u->finger[0]&SOFT_CLICK);
    native_text(W_blank,ds ? tr(ru,"Hold to blank","Чёрный экран") : NULL);
    native_text(W_shortcut,ds ? NULL : tr(ru,"Tap for menu","Нажать для меню"));
    native_text(W_exit,ds ? NULL : tr(ru,"Hold to exit","Удержать для выхода"));
    rect(0,0,960,120,0);
    stick(92,60,46,u->a,u->a>>8);
    stick(868,60,46,u->a>>16,u->a>>24);
    buttons_view(u->b,232,728,60,false);
    native_image(W_sticks,960,120,screen[0]);
    if (ds) {
        rect(0,0,304,148,0);
        u32 light=u->feedback&0xffffff;
        if (light) rect(16,3,272,4,RGB(light));
        for (int i=0;i<2;i++) {
            Ds4Touch q=unpack_touch(u->finger[i]);
            if (q.active) dot(9+q.x*285/1919,10+q.y*127/941,8,i ? INK : GOLD);
        }
    }
    native_image(W_fingers,304,148,ds ? screen[0] : NULL);
}
static void native_present(const UI *u) {
    bool ru=u->prefs.item[LANGUAGE]==RUSSIAN;
    const LabelView *v=&u->labels;
    int page=page_for(u);
    native_page(page);
    native_progress(W_hold,u->hold ? (int)u->hold : -1);
    switch (page) {
    case PAGE_SETTINGS: case PAGE_EDITOR: native_menu(u,ru);break;
    case PAGE_COLORS: native_colors(u,ru);break;
    case PAGE_PLAY: native_game(u,ru);break;
    case PAGE_ICONS: native_icons(v,ru);break;
    case PAGE_TEXT: {
        char s[64];
        int n=v->caret_byte;
        snprintf(s,sizeof s,"%.*s|%s",n,v->draft.s,v->draft.s+n);
        native_text(W_prompt,v->row ? label_button(v->row-1,v->swaps) : tr(ru,"Game name","Название игры"));
        native_text(W_draft,s);
        native_text(W_warning,v->invalid ? tr(ru,"Use English or Russian","Введи текст на русском или английском") :
                    tr(ru,"START   Save     ○   Cancel","START   Сохранить     ○   Отмена"));
        break;
    }
    case PAGE_LINK: {
        ConnectionInfo info=describe_connection(*u);
        native_text(W_message0,u->prefs.ds ? "CroPad    DS4" : "CroPad    HID");
        native_text(W_message1,info.heading);
        native_text(W_message2,info.hint);
        native_text(W_message3,info.recovery ? tr(ru,"Hold X for 2 seconds to reset","Удерживай X 2 секунды для сброса") : info.sub);
        native_text(W_message4,tr(ru,"Hold SELECT + START to exit","Для выхода удерживай SELECT + START"));
        native_progress(W_progress,info.total ? info.left*100/info.total : -1);
        native_text(W_back,u->launch || u->err ? NULL : tr(ru,"△  Back","△  Назад"));
        native_text(W_search,u->err && !info.recovery ? tr(ru,"×  Check again","×  Проверить") :
                    u->launch || u->err ? NULL : tr(ru,"□  Search again","□  Новый поиск"));
        break;
    }
    }
}
