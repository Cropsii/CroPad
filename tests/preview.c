#include "ui.h"
// Render the launcher artwork with the same palette and type as the app.
static void artwork(const char *mode) {
    rect(0,0,960,544,BG);
    if (!strcmp(mode,"icon")) {
        rect(0,0,128,128,GOLD);
        mark(16,25,11,BG);
    } else if (!strcmp(mode,"gate")) {
        mark(53,50,5,GOLD);
        text(109,67,title,ALIGN_LEFT,INK,"CroPad");
    } else {
        for (int x=20; x<840; x+=16)
            for (int y=134; y<500; y+=16) dot(x,y,1,LINE);
        mark(383,47,51,PANEL);
        mark(40,42,4,GOLD);
        text(84,55,title,ALIGN_LEFT,INK,"CroPad");
        text(41,95,small,ALIGN_LEFT,DIM,"BLUETOOTH  HID");
    }
}
// Documentation sheet uses the exact same drawing paths as the Vita picker.
static void library(bool ru) {
    rect(0,0,960,544,BG);
    for(int page=0;page<ICON_PAGES;page++) {
        int x=page%3*320,y=page/3*272;
        mid(x+160,y+32,icon_group(page,ru),GOLD);
        box(x+10,y+54,300,205,6,PANEL);
        for(int j=0;j<ICON_PAGE;j++)
            draw_icon(x+35+j%ICON_COLS*50,y+81+j/ICON_COLS*50,icon_grid[page*ICON_PAGE+j].id,INK,PANEL,3);
    }
}
int main(int argc,char **argv){
 UI u={.launch=argc==1,.battery=91,.remaining=90,.a=CENTER,.b=8<<16,.st=DISC,.prefs=defaults};
 if(argc>1&&!strcmp(argv[1],"game")){u.st=LIVE;u.rates=(Rates){498,120,87,true,true};u.prefs.item[2]=u.prefs.item[3]=FRONT;u.b|=1|64;}
 if(argc>1&&!strcmp(argv[1],"settings")){u.launch=1;u.row=RATE;}
 if(argc>1&&!strcmp(argv[1],"error")){u.launch=1;u.err=LOCK_HELD;}
 if(argc>1&&!strcmp(argv[1],"reset-failed")){u.launch=1;u.err=LOCK_HELD;u.reset_error=true;}
 if(argc>1&&!strcmp(argv[1],"back")){u.st=RETURNING;u.remaining=37;}
 if(argc>1&&!strcmp(argv[1],"ok")){u.st=RETURNING|LINK|INTERRUPT|CONTROL;u.ready=1;}
 if(argc>1&&!strcmp(argv[1],"expired")){u.st=EXPIRED;}
 if(argc>1&&!strcmp(argv[1],"ds4")){
   u.st=LIVE;u.prefs.ds=1;u.prefs.gyro=1;u.rates=(Rates){497,120,204,true,true};
   u.feedback=0x18782ff;u.finger[0]=pack_touch(270,600,1);u.finger[1]=pack_touch(1602,323,2);
 }
 if(argc>1&&!strcmp(argv[1],"ds4menu")){u.launch=1;u.prefs.ds=1;}
 if(argc>1&&!strcmp(argv[1],"known")){u.launch=1;u.saved=true;}
 if(argc>1&&!strcmp(argv[1],"reconnect")){u.saved=u.rejoin=true;u.st=RETURNING;u.remaining=18;u.dial=D_CTRL;}
 if(argc>1&&!strcmp(argv[1],"nopair")){u.saved=u.rejoin=true;u.st=RETURNING;u.dial=D_FAILED;u.dial_code=(int)0x802f0202u;}
 u.prefs.item[THEME]=CLASSIC_THEME;
 if(argc>1&&!strcmp(argv[1],"theme")){u.launch=1;u.row=THEME;}
 if(argc>2&&!strcmp(argv[2],"ru"))u.prefs.item[LANGUAGE]=RUSSIAN;
 if(argc>1&&!strcmp(argv[1],"language")){u.launch=1;u.row=LANGUAGE;}
 if(argc>1&&!strcmp(argv[1],"menu")){u.menu=true;u.st=LIVE;u.prefs.ds=1;u.prefs.gyro=1;u.b|=128;u.a=STICKS(194,40,33,124);}
 if(argc>1&&(!strcmp(argv[1],"isaac")||!strcmp(argv[1],"labels")||!strcmp(argv[1],"keyboard")||!strcmp(argv[1],"off"))){
   LabelBank bank=initial_labels;
   bank.slot=strcmp(argv[1],"off")!=0;
   select_game(&u.labels,&bank);
   if(!strcmp(argv[1],"isaac")) {u.st=LIVE;u.rates=(Rates){498,120,87,true,true};}
   else {
     u.launch=1;
     u.labels.open=true;u.labels.row=bank.slot;
     if(!strcmp(argv[1],"keyboard")){
       u.labels.typing=true;u.labels.russian=u.prefs.item[LANGUAGE]==RUSSIAN;
       strcpy(u.labels.draft.s,action_text(&u.labels.game,0,u.labels.russian));
     }
   }
 }
 if(argc>1&&(!strncmp(argv[1],"icons",5)||!strcmp(argv[1],"triggers")||!strcmp(argv[1],"layout")||!strcmp(argv[1],"shooter"))){
   bool ru=u.prefs.item[LANGUAGE]==RUSSIAN;
   LabelBank bank=initial_labels;
   bank.slot=2;bank.swaps[2]=SWAP_BOTH;
   GameLabels *g=&bank.games[1];
   strcpy(g->name.s,"RoR 2");
   strcpy(g->action[LABEL_R2].s,ru ? "Огонь" : "Fire");
   strcpy(g->action[LABEL_R].s,ru ? "Доп. атака" : "Secondary");
   g->icon[LABEL_R2]=ICON_TARGET;
   select_game(&u.labels,&bank);
   if(!strcmp(argv[1],"shooter")){u.st=LIVE;u.b|=32;}
   else {
     u.launch=1;u.row=LAYOUT;
     u.labels.open=!strcmp(argv[1],"triggers");u.labels.row=LABEL_R+1;
     if(!strncmp(argv[1],"icons",5)){
       int page=argv[1][5] ? argv[1][5]-'1' : 0;
       if(page<0||page>=ICON_PAGES)return 1;
       u.labels.open=u.labels.picking=true;
       u.labels.cursor=page*ICON_PAGE+(int[]){7,0,1,0,4,0}[page];
       if (page) u.labels.game.action[LABEL_R2]=(Caption){0};
     }
   }
 }
 if(argc>1&&(!strcmp(argv[1],"icon")||!strcmp(argv[1],"gate")||!strcmp(argv[1],"background")))
   artwork(argv[1]);
 else if(argc>1&&!strcmp(argv[1],"library"))library(u.prefs.item[LANGUAGE]==RUSSIAN);
 else draw(u);
 fwrite(screen,1,sizeof screen,stdout);
}
