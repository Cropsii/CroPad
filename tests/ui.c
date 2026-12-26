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
            assert(width(body,value(u.prefs,i)) < 146);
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
