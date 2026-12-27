// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "paf_view.h"

#include <stdatomic.h>

typedef struct { u32 direction,since,delay; bool pending; } ListRepeat;

// Report the frame consumed by PAF, not the last one queued for display.
// Negative values encode the editor so its rows cannot acknowledge settings.
static atomic_int rendered_row;
static void list_rendered(const UI *u) {
    atomic_store(&rendered_row,u->labels.open ? -1-u->labels.row : u->row);
}

// Only the vertical list repeats. An action wins over a simultaneous repeat.
// Never catch up with a burst of steps after a stall or across a page change.
static u32 list_input(ListRepeat *repeat,UI *u,u32 held,u32 pressed,u32 time) {
    LabelView *v=&u->labels;
    if(v->open && (v->typing || v->picking)){
        *repeat=(ListRepeat){0};
        return pressed;
    }
    const u32 vertical=SCE_CTRL_UP|SCE_CTRL_DOWN;
    u32 direction=held&vertical;
    if(direction)pressed&=~(SCE_CTRL_LEFT|SCE_CTRL_RIGHT);
    bool step=(pressed&direction)!=0;
    pressed&=~vertical;
    int row=v->open ? v->row : u->row;
    int last=v->open ? (v->slot ? LABEL_BUTTONS : 0) : PROFILE_ROW;
    int shown=atomic_load(&rendered_row);
    if(v->open)shown=-1-shown;
    // At most one automatic step may be in flight. If the user confirms
    // before PAF takes it, apply the action to the still-visible selection.
    if(shown==row)repeat->pending=false;
    if(repeat->pending && pressed && shown>=0 && shown<=last)row=shown;
    if(!direction || direction==vertical || pressed) {
        repeat->direction=0;
        if(pressed)repeat->pending=false;
    } else {
        if(step) {
            *repeat=(ListRepeat){direction,time,400000u,false};
        } else if(held==repeat->direction && shown==row && time-repeat->since>=repeat->delay) {
            step=true;
            repeat->since=time;
            repeat->delay=140000u;
            repeat->pending=true;
        }
        if(step) {
            if(direction==SCE_CTRL_UP && row>0)row--;
            if(direction==SCE_CTRL_DOWN && row<last)row++;
        }
    }
    if(v->open)v->row=row;
    else u->row=row;
    // A shortcut never edits the last setting, even with a direction held.
    if(!v->open && row==PROFILE_ROW){
        if(pressed&SCE_CTRL_CROSS)return SCE_CTRL_CIRCLE;
        pressed&=~(SCE_CTRL_LEFT|SCE_CTRL_RIGHT);
    }
    return pressed;
}

// SELECT is a menu shortcut on release, so SELECT + START remains reserved.
static bool palette_select(bool *armed,u32 held,u32 pressed,bool settings) {
    bool tap=*armed && !held && settings;
    if(!settings || held!=SCE_CTRL_SELECT)*armed=false;
    else if(pressed&SCE_CTRL_SELECT)*armed=true;
    return tap;
}

// Palette edits are a preview until Apply. Consume every event on this page,
// including START, so no button can accidentally launch a connection.
static bool palette_action(UI *u,bool select,int id,u32 pressed) {
    if(!u->coloring){
        if(u->labels.open || (!select && id!=W_palette))return false;
        u->draft_color=u->prefs.wave;
        u->coloring=true;
        return true;
    }
    int index=u->draft_color&~WAVE_STILL;
    if(id==W_dismiss || (pressed&SCE_CTRL_CIRCLE))u->coloring=false;
    else if(id==W_apply || (pressed&SCE_CTRL_CROSS)){
        u->prefs.wave=u->draft_color;
        u->coloring=false;
    }else if(id==W_motion || (pressed&SCE_CTRL_SQUARE))u->draft_color^=WAVE_STILL;
    else {
        if(id>=W_swatch0 && id<=W_swatch11 && (id-W_swatch0)%3==0)
            index=(id-W_swatch0)/3;
        else if(pressed&SCE_CTRL_LEFT)index=(index+WAVE_COLORS-1)%WAVE_COLORS;
        else if(pressed&SCE_CTRL_RIGHT)index=(index+1)%WAVE_COLORS;
        else if(pressed&(SCE_CTRL_UP|SCE_CTRL_DOWN))index=(index+6)%WAVE_COLORS;
        u->draft_color=(u->draft_color&WAVE_STILL)|index;
    }
    return true;
}

// Only UI actions are mapped. Pairing consent, forgetting a host and
// session reset always require a physical press.
static u32 widget_action(UI *u,int id,bool *start,int *tap) {
    LabelView *v=&u->labels;
    switch(page_for(u)) {
    case PAGE_SETTINGS:
        if(id>=W_map0 && id<=W_map5) {
            u->row=id<W_map4 ? id-W_map0 : LAYOUT;
            return 0;
        }
        if(id>=W_ROW && id<W_ROW+NROWS){
            int row=id-W_ROW;
            if(u->row==row)return SCE_CTRL_CROSS;
            u->row=row;
            return 0;
        }
        if(id==W_footer0)return SCE_CTRL_CIRCLE;
        if(id==W_footer1)return SCE_CTRL_SQUARE;
        if(id==W_footer2)*start=true;
        if(id==W_extra && !u->menu)return SCE_CTRL_RTRIGGER;
        if(id==W_aux && u->prefs.ds)return SCE_CTRL_LTRIGGER;
        break;
    case PAGE_EDITOR:
        if(id>=W_map0 && id<=W_map5 && v->slot) {
            v->row=1+id-W_map0;
            return 0;
        }
        if(id>=W_ROW && id<=W_ROW+LABEL_BUTTONS && (v->slot || id==W_ROW)){
            int row=id-W_ROW;
            if(v->row==row)return SCE_CTRL_CROSS;
            v->row=row;
            return 0;
        }
        if(id==W_footer0)return SCE_CTRL_CIRCLE;
        if(id==W_footer1)return SCE_CTRL_TRIANGLE;
        if(id==W_footer2 && v->row)return SCE_CTRL_RIGHT;
        if(id==W_extra)return SCE_CTRL_LTRIGGER;
        if(id==W_aux)return SCE_CTRL_RTRIGGER;
        break;
    case PAGE_ICONS:
        if(id>=W_cell0 && id<=W_cell23 && !((id-W_cell0)%2))*tap=(id-W_cell0)/2;
        if(id==W_pick0)return SCE_CTRL_CIRCLE;
        if(id==W_pick1)return SCE_CTRL_LTRIGGER;
        if(id==W_pick2)return SCE_CTRL_RTRIGGER;
        if(id==W_pick3)return SCE_CTRL_SQUARE;
        break;
    case PAGE_LINK:
        if(u->err && !u->launch && id==W_search)return SCE_CTRL_CROSS;
        if(!u->err && !u->launch && id==W_back)return SCE_CTRL_TRIANGLE;
        if(!u->err && !u->launch && id==W_search)return SCE_CTRL_SQUARE;
        break;
    }
    return 0;
}
