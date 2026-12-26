#include "ui.h"
int main(int argc,char **argv){
 UI u={.launch=argc==1,.battery=91,.remaining=90,.a=CENTER,.b=8<<16,.st=DISC,.prefs=defaults};
 if(argc>1&&!strcmp(argv[1],"game")){u.st=LIVE;u.rates=(Rates){498,120,87,true,true};u.prefs.item[2]=u.prefs.item[3]=FRONT;u.b|=1|64;}
 if(argc>1&&!strcmp(argv[1],"settings")){u.launch=1;u.row=RATE;}
 if(argc>1&&!strcmp(argv[1],"error"))u.err=LOCK_HELD;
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
 draw(u);
 fwrite(screen,1,sizeof screen,stdout);
}
