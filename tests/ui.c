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
    for(int err=-120;err<=-101;err++){
        u.notice=err;
        const char *message=startup_error(ru,err);
        assert(width(body,message)<430);
        assert(err==-120 || !strstr(message,ru ? "Перезагрузи" : "Restart"));
        draw(u);
    }
    u.notice=0;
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
    u.labels.picking=true;
    for (int j=0;j<ICON_PAGES;j++) {
        u.labels.cursor=j*ICON_PAGE;
        draw(u);
    }
    u.labels.picking=false;
    u.labels.cursor=0;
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
    u.st=LINK|RETURNING;
    u.saved=u.rejoin=true;
    u.remaining=12;
    for(int phase=D_HOST;phase<=D_RETRY;phase++){
        u.dial=phase;
        ConnectionInfo info=describe_connection(u);
        assert(!info.icon && info.total==DIAL_SEC && info.left==12);
        assert(strstr(info.heading,"Bluetooth") && width(body,info.hint)<900);
        assert(!can_reconnect_ds4(&u));
        draw(u);
    }
    u.dial=D_FAILED;u.dial_code=4;
    ConnectionInfo busy=describe_connection(u);
    assert(can_reconnect_ds4(&u) && strstr(busy.sub,"Vita"));
    assert(width(body,busy.hint)<900 && width(body,busy.sub)<900);
    draw(u);
    u.prefs.ds=0;
    assert(!can_reconnect_ds4(&u));
    u.prefs.ds=1;u.ready=1;
    assert(!can_reconnect_ds4(&u));
    u.ready=0;u.st|=EXPIRED;
    assert(!can_reconnect_ds4(&u));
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
static void check_icons(void) {
    static u8 pixels[ICON_COUNT][27*27];
    bool seen[ICON_COUNT]={false};
    assert(ICON_COUNT==145);
    for (int i=0;i<ICON_COUNT-1;i++) {
        IconEntry e=icon_grid[i];
        assert(e.id && e.id<ICON_COUNT && !seen[e.id] && icon_cell(e.id)==i);
        assert(*e.en && *e.ru && width(body,e.en)<430 && width(body,e.ru)<430);
        rect(0,0,40,40,BG);
        hint_icon(20,20,e.id,INK,BG);
        for (int y=0;y<40;y++) for (int x=0;x<40;x++) if (screen[y][x]==INK) {
            assert(x>=7 && x<=33 && y>=7 && y<=33);
            pixels[e.id][(y-7)*27+x-7]=1;
        }
        seen[e.id]=true;
    }
    for (int i=1;i<ICON_COUNT;i++)
        for (int j=0;j<i;j++) assert(memcmp(pixels[i],pixels[j],sizeof pixels[i]));
    puts("OK 144 distinct nonempty icons, unique IDs, both languages, shoulder bounds");
}
static void check_shoulder_centres(void) {
    UI u={.prefs=defaults,.st=LIVE,.a=CENTER,.b=8u<<16};
    u.labels.slot=1;
    for(int swap=0;swap<=SWAP_BOTH;swap++)for(int held=0;held<=1;held++){
        u.labels.swaps=swap;
        u.b=(8u<<16)|(held ? 48u : 0);
        for(int i=0;i<LABEL_BUTTONS;i++){
            u.labels.game.icon[i]=i+1;
            strcpy(u.labels.game.action[i].s,"ЖЖЖЖЖЖЖЖЖЖЖЖ");
        }
        draw(u);
        for(int side=0;side<2;side++){
            int button=label_index(LABEL_L+side,swap);
            int stick=side ? 868 : 92;
            u32 bg=held ? GOLD : BG;
            rect(0,0,32,32,bg);
            hint_icon(16,16,u.labels.game.icon[button],held ? BG : INK,bg);
            for(int y=0;y<32;y++)
                assert(!memcmp(&screen[213-16+y][stick-16],screen[y],32*sizeof(u32)));
        }
    }
    puts("OK Classic shoulder symbols centred above both sticks through swaps and presses");
}
int main(void) {
    check_icons();
    check_shoulder_centres();
    check_language(ENGLISH);
    check_language(RUSSIAN);
    puts("OK English and Russian settings widths, game controls, DS4 touch extremes and error frames");
    return 0;
}
