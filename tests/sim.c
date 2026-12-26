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
    test_editor();
    UI ui={0}; StartupLog log={0}; bool bound=false;
    valid=0;
    assert(driver_ready(&log,&ui,&bound)==-120&&!bound&&!opened&&!ended);
    valid=1;idle=0;
    assert(driver_ready(&log,&ui,&bound)==-117&&!bound&&!opened&&!ended);
    idle=1;
    puts("OK incompatible and busy resident drivers never opened or stopped");
    assert(!run_app());
    assert(off==1&&on==1&&neutral_count==11&&detected==1);
    assert(opened==2&&ended==2&&armed==2&&cleanup==1&&exited==1);
    puts("OK live app: confirm, screen off/wake, menu neutral, remap, disconnect, reconnect, exit");
}
