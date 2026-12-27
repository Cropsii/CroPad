#define APP_SIM
#define main run_app
#include "../src/app.c"
#undef main
#include "paf_input.h"
static int valid=1,idle=1;
int cro141Call(int op,u32 b,u32 a){
    switch(op){
    case ABI:return valid?DRIVER_ABI:0;
    case OPEN:opened++;return 0;
    case ARM:armed++;return 0;
    case END:ended++;return 0;
    case IDLE:return idle;
    case POLL:
        if(frame==358){assert(b&64);assert(poll_rate(b)==POLL_FAST);return POLL_BUSY;}
        if(frame==359){assert(b&64);detected++;}
        if(frame==360)assert(!(b&64));
        if(frame>=340&&frame<=350){assert((b&0xf0fffu)==(8u<<16)&&a==CENTER);neutral_count++;}
        return LINK|CONTROL|INTERRUPT|((opened==armed)?LIVE:0);
    default:return 0;
    }
}
static void test_layouts(void) {
    for (u8 swaps=0;swaps<=3;swaps++) {
        for (u32 bits=0;bits<4096;bits++) {
            u32 expected=bits&~0xf0u;
            for (int i=0;i<2;i++) {
                bool swap=swaps&(1<<i);
                if (bits&(16u<<i)) expected|=(swap ? 64u : 16u)<<i;
                if (bits&(64u<<i)) expected|=(swap ? 16u : 64u)<<i;
            }
            assert(map_shoulders(bits|(7u<<16),swaps)==(expected|(7u<<16)));
            assert(map_shoulders(expected,swaps)==bits);
        }
    }
    UI u={.prefs=defaults,.row=LAYOUT};
    edit(&u,SCE_CTRL_RIGHT);assert(u.labels.swaps==SWAP_BOTH);
    edit(&u,SCE_CTRL_RIGHT);assert(u.labels.swaps==SWAP_R);
    edit(&u,SCE_CTRL_CROSS);assert(u.labels.swaps==SWAP_L);
    edit(&u,SCE_CTRL_LEFT);assert(u.labels.swaps==SWAP_R);
    edit(&u,SCE_CTRL_SQUARE);assert(!u.labels.swaps);
    LabelBank bank=initial_labels;
    LabelView v={.open=true};
    select_game(&v,&bank);
    assert(edit_labels(&v,&bank,false,SCE_CTRL_TRIANGLE,false,-1));
    assert(!v.slot && v.swaps==SWAP_BOTH);
    edit_labels(&v,&bank,false,SCE_CTRL_RTRIGGER,false,-1);
    assert(v.slot==1 && !v.swaps);
    edit_labels(&v,&bank,false,SCE_CTRL_TRIANGLE,false,-1);
    v.row=LABEL_L+1;
    edit_labels(&v,&bank,false,SCE_CTRL_CROSS,false,-1);
    assert(v.typing && !strcmp(v.draft.s,"Active item"));
    strcpy(v.draft.s,"Use");
    edit_labels(&v,&bank,false,0,true,-1);
    assert(!strcmp(bank.games[0].action[LABEL_L2].s,"Use") && !v.game.active_item);
    edit_labels(&v,&bank,false,SCE_CTRL_RTRIGGER,false,-1);
    assert(!v.swaps);
    edit_labels(&v,&bank,false,SCE_CTRL_LTRIGGER,false,-1);
    assert(v.swaps==SWAP_BOTH && label_index(LABEL_L,v.swaps)==LABEL_L2);
    puts("OK 16384 input combinations, menu layout, independent slots, labels follow triggers");
}
static void test_icons(void) {
    LabelBank bank=initial_labels;
    bank.slot=1;bank.swaps[1]=SWAP_L;
    LabelView v={.open=true};
    select_game(&v,&bank);
    assert(icon_row_at(419,151)==-1 && icon_row_at(20,198)==-1);
    assert(!edit_labels(&v,&bank,false,0,false,icon_row_at(419,386)));
    assert(v.picking && v.row==LABEL_L+1 && icon_grid[v.cursor].id==ICON_BOLT);
    edit_labels(&v,&bank,false,SCE_CTRL_RIGHT,false,-1);
    edit_labels(&v,&bank,false,SCE_CTRL_CIRCLE,false,-1);
    assert(v.open && !v.picking && v.game.icon[LABEL_L2]==ICON_BOLT);
    edit_labels(&v,&bank,false,SCE_CTRL_RIGHT,false,-1);
    assert(edit_labels(&v,&bank,false,SCE_CTRL_SQUARE,false,-1));
    assert(!v.game.icon[LABEL_L2] && v.game.active_item);
    edit_labels(&v,&bank,false,SCE_CTRL_RIGHT,false,-1);
    edit_labels(&v,&bank,false,SCE_CTRL_LTRIGGER,false,-1);
    edit_labels(&v,&bank,false,SCE_CTRL_UP,false,-1);
    edit_labels(&v,&bank,false,SCE_CTRL_LEFT,false,-1);
    assert(v.slot==1 && v.cursor==ICON_COUNT-2);
    assert(edit_labels(&v,&bank,false,SCE_CTRL_CROSS,false,-1));
    assert(bank.games[0].icon[LABEL_L2]==144);
    assert(icon_at(ICON_X-1,ICON_Y)==-1 && icon_at(ICON_X,ICON_Y+ICON_H*ICON_ROWS)==-1);
    for (int j=0;j<ICON_COUNT-1;j++) {
        edit_labels(&v,&bank,false,SCE_CTRL_LEFT,false,-1);
        if (!(j%ICON_PAGE)) edit_labels(&v,&bank,false,SCE_CTRL_RTRIGGER,false,-1);
        int hit=icon_at(ICON_X+j%ICON_COLS*ICON_W+5,ICON_Y+j%ICON_PAGE/ICON_COLS*ICON_H+5);
        assert(edit_labels(&v,&bank,false,0,false,hit));
        assert(bank.games[0].icon[LABEL_L2]==icon_grid[j].id && !v.picking);
        assert(!v.game.icon[LABEL_L] && v.game.active_item && v.swaps==SWAP_L);
    }
    puts("OK six icon pages, touch selection, wrapping, cancel, icon-only reset, swapped trigger");
}
static void test_editor(void) {
    LabelBank bank=initial_labels;
    LabelView v={.open=true};
    select_game(&v,&bank);
    assert(!v.slot);
    assert(edit_labels(&v,&bank,true,SCE_CTRL_CROSS,false,-1));
    assert(v.slot==1 && !strcmp(action_text(&v.game,LABEL_L2,true),"Активка"));
    assert(v.game.icon[LABEL_L2]==ICON_BOLT);
    edit_labels(&v,&bank,true,SCE_CTRL_DOWN,false,-1);
    edit_labels(&v,&bank,true,SCE_CTRL_CROSS,false,-1);
    edit_labels(&v,&bank,true,SCE_CTRL_SQUARE,false,-1);
    assert(!strcmp(v.draft.s,"Активк"));
    edit_labels(&v,&bank,true,SCE_CTRL_CIRCLE,false,-1);
    assert(!v.typing && !strcmp(action_text(&v.game,LABEL_L2,false),"Active item"));
    edit_labels(&v,&bank,true,SCE_CTRL_RTRIGGER,false,-1);
    edit_labels(&v,&bank,true,SCE_CTRL_UP,false,-1);
    assert(v.slot==2 && v.row==LABEL_R+1);
    edit_labels(&v,&bank,true,SCE_CTRL_LEFT,false,-1);
    assert(v.picking && v.cursor==0);
    edit_labels(&v,&bank,true,SCE_CTRL_RTRIGGER,false,-1);
    assert(v.picking && v.slot==2 && v.cursor==ICON_PAGE);
    assert(edit_labels(&v,&bank,true,SCE_CTRL_CROSS,false,-1));
    assert(!v.picking && v.game.icon[LABEL_R]==ICON_SWORD);
    edit_labels(&v,&bank,true,SCE_CTRL_CROSS,false,-1);
    int tap=key_at(KEY_X+4*KEY_W+5,KEY_Y+KEY_H+5);
    edit_labels(&v,&bank,true,0,false,tap);
    edit_labels(&v,&bank,true,SCE_CTRL_RTRIGGER,false,-1);
    edit_labels(&v,&bank,true,SCE_CTRL_CROSS,false,-1);
    assert(!strcmp(v.draft.s,"Пg"));
    assert(edit_labels(&v,&bank,true,0,true,-1));
    assert(!v.typing && v.open);
    edit_labels(&v,&bank,true,SCE_CTRL_LTRIGGER,false,-1);
    assert(v.game.active_item && v.slot==1);
    edit_labels(&v,&bank,true,SCE_CTRL_RTRIGGER,false,-1);
    assert(!strcmp(v.game.action[LABEL_R].s,"Пg") && v.game.icon[LABEL_R]==ICON_SWORD);
    edit_labels(&v,&bank,true,SCE_CTRL_UP,false,-1);
    edit_labels(&v,&bank,true,SCE_CTRL_SQUARE,false,-1);
    assert(!v.game.icon[LABEL_R] && !*v.game.action[LABEL_R].s);
    assert(key_at(KEY_X-1,KEY_Y)==-1 && key_at(KEY_X,KEY_Y+KEY_ROWS*KEY_H)==-1);
    puts("OK label editor, slot isolation, text input, touch, icon wrap, cancel and clear");
}
static void test_first_menu(void) {
    for(int path=0;path<3;path++){
        UI u={.prefs=defaults,.launch=1};
        u.prefs.item[THEME]=VITA_THEME;
        ListRepeat repeat={0};
        bool start=false;
        int tap=-1;
        u32 action=SCE_CTRL_CIRCLE;
        if(path==1)action=widget_action(&u,W_footer0,&start,&tap);
        if(path==2){
            list_input(&repeat,&u,SCE_CTRL_DOWN,SCE_CTRL_DOWN,0);
            assert(u.row==1);
            u.row=PROFILE_ROW;
            action=list_input(&repeat,&u,SCE_CTRL_CROSS,SCE_CTRL_CROSS,8000u);
        }
        assert(open_profiles(&u,action) && page_for(&u)==PAGE_EDITOR && !start);
        LabelBank bank=initial_labels;
        edit_labels(&u.labels,&bank,false,SCE_CTRL_CIRCLE,false,-1);
        assert(page_for(&u)==PAGE_SETTINGS && u.prefs.item[THEME]==VITA_THEME);
    }
    puts("OK first Vita menu input, Profiles via Circle, touch and Cross, back without changing theme");
}
static void test_paf_selection(void) {
    UI u={.prefs=defaults,.launch=1};
    bool start=false;
    int tap=-1;
    ListRepeat repeat={0};
    for(int dir=1; dir>=-1; dir-=2){
        u32 key=dir>0 ? SCE_CTRL_DOWN : SCE_CTRL_UP;
        for(int j=0;j<=PROFILE_ROW;j++){
            int old=u.row;
            edit(&u,list_input(&repeat,&u,key|SCE_CTRL_LEFT,key|SCE_CTRL_LEFT,0));
            assert(u.row==old+(j==PROFILE_ROW ? 0 : dir));
            assert(!memcmp(&defaults,&u.prefs,sizeof defaults) && !u.labels.swaps);
            assert(!list_input(&repeat,&u,key,0,350000u));
            assert(!list_input(&repeat,&u,0,0,360000u));
        }
    }
    // Hold Down through the timer wrap and the entire list, then press X
    // with Down still held. The footer and the Profiles shortcut must agree.
    u32 t=UINT32_MAX-200000u,down=SCE_CTRL_DOWN,x=SCE_CTRL_CROSS;
    for(u32 dt=0;dt<=2000000u;dt+=8000u){
        if(dt%32000u==0)list_rendered(&u);
        edit(&u,list_input(&repeat,&u,down,dt ? 0 : down,t+dt));
        int expected=dt<400000u ? 1 : 2+(dt-400000u)/144000u;
        assert(u.row==(expected<PROFILE_ROW ? expected : PROFILE_ROW));
    }
    u32 action=list_input(&repeat,&u,down|x,x,t+2100000u);
    assert(action==SCE_CTRL_CIRCLE && action==widget_action(&u,W_footer0,&start,&tap));
    assert(!memcmp(&defaults,&u.prefs,sizeof defaults));
    u.labels.open=true;
    u.labels.slot=1;
    assert(!list_input(&repeat,&u,down,0,t+4000000u) && !u.labels.row);
    list_input(&repeat,&u,down,down,0);
    list_rendered(&u);
    list_input(&repeat,&u,down,0,1000000u);
    assert(u.labels.row==2);
    list_rendered(&u);
    assert(list_input(&repeat,&u,down|x,x,1140000u)==x && u.labels.row==2);
    u.labels.open=false;
    list_input(&repeat,&u,SCE_CTRL_UP,SCE_CTRL_UP,0);
    assert(u.row==NROWS-1);
    // A repeat due on the same tick as X must not change the next row.
    u.row=0;
    list_input(&repeat,&u,down,down,0);
    edit(&u,list_input(&repeat,&u,down|x,x,400000u));
    assert(u.row==1 && u.prefs.item[1]==FRONT && u.prefs.item[2]==REAR);
    // Freeze drawing on Language for several repeat intervals. Even if
    // Up is released before X, the pending Theme row must not be changed.
    u.row=PROFILE_ROW;
    list_input(&repeat,&u,SCE_CTRL_UP,SCE_CTRL_UP,0);
    assert(u.row==LANGUAGE);
    list_rendered(&u);
    list_input(&repeat,&u,SCE_CTRL_UP,0,400000u);
    list_input(&repeat,&u,SCE_CTRL_UP,0,950000u);
    assert(u.row==THEME);
    list_input(&repeat,&u,0,0,960000u);
    edit(&u,list_input(&repeat,&u,x,x,970000u));
    assert(u.row==LANGUAGE && u.prefs.item[LANGUAGE]==RUSSIAN &&
           u.prefs.item[THEME]==CLASSIC_THEME);
    puts("OK PAF stalled frame, held Up, release and confirm stay on the rendered row");
    assert(widget_action(&u,W_ROW+RATE,&start,&tap)==0 && u.row==RATE);
    assert(widget_action(&u,W_ROW+RATE,&start,&tap)==SCE_CTRL_CROSS);
    for(int i=0;i<LABEL_BUTTONS;i++) {
        u.labels.open=false;
        assert(!widget_action(&u,W_map0+i,&start,&tap));
        assert(u.row==(i<4 ? i : LAYOUT));
        u.labels.open=true;
        u.labels.slot=1;
        assert(!widget_action(&u,W_map0+i,&start,&tap));
        assert(u.labels.row==i+1 && !u.labels.typing && !u.labels.picking);
        assert(widget_action(&u,W_ROW+i+1,&start,&tap)==SCE_CTRL_CROSS);
    }
    assert(!list_input(&repeat,&u,down,down,0) && u.labels.row==LABEL_BUTTONS);
    assert(!start && tap==-1);
    puts("OK PAF taps, held D-pad, Profiles shortcut, simultaneous X, editor, timer wrap and map targets");
}
static void test_palette(void) {
    UI u={.prefs=defaults,.launch=1,.row=LANGUAGE};
    bool armed=false;
    u32 key=SCE_CTRL_SELECT;
    assert(!palette_select(&armed,key,key,true));
    assert(!palette_select(&armed,key|SCE_CTRL_START,SCE_CTRL_START,false));
    assert(!palette_select(&armed,0,0,true));
    assert(!palette_select(&armed,key,key,true));
    assert(palette_select(&armed,0,0,true));
    assert(palette_action(&u,true,-1,0) && page_for(&u)==PAGE_COLORS);
    assert(palette_action(&u,false,W_swatch0,0) && !u.draft_color);
    assert(palette_action(&u,false,-1,SCE_CTRL_LEFT) && u.draft_color==11);
    assert(palette_action(&u,false,-1,SCE_CTRL_DOWN) && u.draft_color==5);
    assert(palette_action(&u,false,-1,SCE_CTRL_SQUARE) && u.draft_color==(5|WAVE_STILL));
    assert(palette_action(&u,false,W_dismiss,0) && u.prefs.wave==WAVE_BLUE && !u.coloring);
    assert(palette_action(&u,false,W_palette,0) && u.draft_color==WAVE_BLUE);
    for(int i=0;i<WAVE_COLORS;i++){
        assert(palette_action(&u,false,W_swatch0+3*i,0) && u.draft_color==i);
    }
    assert(palette_action(&u,false,W_motion,0) && u.draft_color==(11|WAVE_STILL));
    assert(palette_action(&u,false,-1,SCE_CTRL_CROSS) && !u.coloring);
    assert(u.prefs.wave==(11|WAVE_STILL) && u.row==LANGUAGE);
    edit(&u,SCE_CTRL_SQUARE);
    assert(u.prefs.wave==(11|WAVE_STILL));
    u.labels.open=true;
    assert(!palette_action(&u,true,-1,0) && !u.coloring);
    puts("OK wave palette, SELECT chord, all swatches, cancel, apply and reset isolation");
}
int main(void){
    test_palette();
    test_first_menu();
    test_paf_selection();
    test_layouts();test_icons();test_editor();
    UI ui={0}; StartupLog log={0}; bool bound=false;
    valid=0;
    assert(driver_ready(&log,&ui,&bound)==-120&&!bound&&!opened&&!ended);
    valid=1;idle=0;
    assert(driver_ready(&log,&ui,&bound)==-117&&!bound&&!opened&&!ended);
    idle=1;
    puts("OK incompatible and busy resident drivers never opened or stopped");
    assert(!run_app());
    assert(!screen_dark&&neutral_count==11&&detected==1);
    assert(opened==2&&ended==2&&armed==2&&cleanup==1&&exited==1);
    puts("OK live app: confirm, black screen/wake, menu neutral, remap, disconnect, reconnect, exit");
}
