// SPDX-License-Identifier: GPL-3.0-or-later
#include <assert.h>
#include "ui.h"

static void check_language(int lang) {
    UI u = {.prefs=defaults, .launch=1, .battery=100, .a=CENTER, .b=8u<<16};
    u.prefs.item[LANGUAGE] = lang;
    bool ru = lang == RUSSIAN;
    for (int i=0; i<NROWS; i++) {
        assert(width(body,row_name(ru,i)) < 194);
        u.row = i;
        for (int j=0; j<choices[i]; j++) {
            assert(width(body,value(u.prefs,i,u.labels.swaps)) < 146);
            draw(u);
            advance(&u.prefs,i,1);
        }
    }
    assert(u.prefs.item[LANGUAGE] == lang);
    u.rates = (Rates){500,125,250,true,true};
    u.launch = 0;
    u.st = LIVE;
    u.a = STICKS(0,255,255,0);
    u.b = 0xfff;
    draw(u);
    u.prefs.ds = u.prefs.gyro = 1;
    u.feedback = 0x1000000;
    u.finger[0] = pack_touch(0,0,1) | SOFT_PS | SOFT_CLICK;
    u.finger[1] = pack_touch(1919,941,2);
    draw(u);
    u.menu = true;
    draw(u);
    u.menu = false;
    LabelBank bank=initial_labels;
    bank.slot=1;
    select_game(&u.labels,&bank);
    for (int i=0;i<ICON_COUNT;i++) {
        for (int j=0;j<LABEL_BUTTONS;j++) {
            u.labels.game.icon[j]=i;
            strcpy(u.labels.game.action[j].s,"ЖЖЖЖЖЖЖЖЖЖЖЖ");
        }
        draw(u);
    }
    assert(width(small,u.labels.game.action[LABEL_R].s)<=197);
    u.menu=u.labels.open=true;
    u.b=8u<<16;
    for (int layout=0;layout<=SWAP_BOTH;layout++) {
        u.labels.swaps=layout;
        for (int row=0;row<=LABEL_BUTTONS;row++) {
            u.labels.row=row;
            draw(u);
            for (int i=0;i<4;i++)
                assert((screen[157+77*(i/2)][599+122*(i%2)]==GOLD)==(row==i+1));
            for (int i=0;i<2;i++)
                assert((screen[134][563+314*i]==GOLD)==(row==LABEL_L+1+i));
        }
    }
    u.labels.typing=true;
    u.labels.russian=ru;
    for (int upper=0;upper<2;upper++) {
        u.labels.uppercase=upper;
        draw(u);
        for (int key=0;key<KEY_COLS*KEY_ROWS;key++) {
            Caption c={0};
            caption_key(key,ru,upper,c.s);
            assert(caption_length(&c)==1);
        }
    }
    for (int i=0;i<20;i++) type_key(&u.labels);
    assert(caption_length(&u.labels.draft)==LABEL_LENGTH);
    for (int i=0;i<20;i++) erase_key(&u.labels);
    assert(!caption_length(&u.labels.draft));
    u.labels.open=u.menu=false;
    u.st = RETURNING;
    u.rejoin = true;
    u.dial = D_FAILED;
    u.dial_code = (int)0x802f0202u;
    draw(u);
    u.err = LOCK_HELD;
    u.launch = 1;
    draw(u);
    u.reset_error = true;
    draw(u);
    u.err = STORAGE_ERROR;
    draw(u);
}
int main(void) {
    check_language(ENGLISH);
    check_language(RUSSIAN);
    puts("OK English and Russian settings widths, game controls, DS4 touch extremes and error frames");
    return 0;
}
