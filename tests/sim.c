#define APP_SIM
#define main run_app
#include "../src/app.c"
#undef main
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
int main(void){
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
