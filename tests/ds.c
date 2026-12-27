// SPDX-License-Identifier: GPL-3.0-or-later
#define DS_SIM
#define TIMING_SIM
#include "virtual_vita.h"
static int contains(const u8 *buf,int n,const u8 *needle,int size){
    for(int i=0;i<=n-size;i++)if(!memcmp(buf+i,needle,size))return 1;
    return 0;
}
static void check_sdp(void){
    Pad p;reset(&p);
    u8 search[]={2,0,1,0,8,53,3,25,0x12,0,0,5,0};
    assert(sdp(&p,search,sizeof search,48)==10&&!p.queried);
    p.ds=true;
    assert(sdp(&p,search,sizeof search,48)==14&&p.response[12]==2&&!p.queried);
    search[8]=0x10;search[9]=2;
    assert(sdp(&p,search,sizeof search,48)==18&&p.response[12]==1&&p.response[16]==2);
    u8 req[]={6,0,1,0,15,53,3,25,0x10,2,2,0,53,5,10,0,0,255,255,0,0,0};
    u8 combined[512]={0};int size=0;
    for(int i=0;i<16;i++){
        int n=sdp(&p,req,req[4]+5,48);
        assert(n>=8 && n<=48 && p.response[0]==7);
        int part=256*p.response[5]+p.response[6];
        assert(part>0&&part+size<=512);
        memcpy(combined+size,p.response+7,part);size+=part;
        if(!p.response[7+part])break;
        req[4]=17;memcpy(req+19,p.response+7+part,3);
    }
    assert(size==3+combined[1]*256+combined[2]);
    assert(contains(combined,size,ds4_hid_report_descriptor,ds4_hid_report_descriptor_size));
    u8 ids[]={9,2,1,9,5,0x4c,9,2,2,9,9,0xcc};
    assert(contains(combined,size,ids,sizeof ids));
    u8 one[]={4,0,1,0,14,0,1,0,2,2,0,53,5,10,0,0,255,255,0};
    int n=sdp(&p,one,sizeof one,512);
    assert(p.response[0]==5 && contains(p.response,n,ids,sizeof ids));
    puts("OK DS4 HID + Device ID SDP, 054c:09cc, browse and 48-byte continuation, HID fallback isolated");
}
static void dump_packet(const u8 *wire,int n){
    printf("WIRE ");
    for(int i=0;i<n;i++)printf("%02x",wire[i]);
    puts("");
}
static int sceTouchPeek(int port,SceTouchData *t,int n){
    if (frame>=31 && frame<=35 && port==0) {
        t->reportNum=1;
        t->report[0].x=960;
        t->report[0].y=544;
    }
    if(frame==90 && port==0){
        t->reportNum=4;
        t->report[0].x=652;t->report[0].y=390;t->report[0].id=1;
        t->report[1].x=1267;t->report[1].y=685;t->report[1].id=2;
        t->report[2].x=720;t->report[2].y=900;
        t->report[3].x=1050;t->report[3].y=900;
    }
    if(port==1 && frame==90){
        t->reportNum=2;t->report[0].x=100;t->report[0].y=140;
        t->report[1].x=1800;t->report[1].y=140;
    }
    return 1;
}
static int sceCtrlPeekBufferPositive(int port,SceCtrlData *c,int n){
    ++frame;assert(frame<760);clock_us=us;
    if(active==RUNNING)service(clock_us);
    finish_stop();
    c->timeStamp=us;
    if (frame>=23 && frame<=49) {
        assert(ds_wire[8]==8 && !ds_wire[9] && !(ds_wire[10]&3));
        assert((ds_wire[38]&128) && (ds_wire[42]&128));
    }
    switch(frame){
    case 3:assert(pad.ds);join();break;
    case 5:case 100:c->buttons=SCE_CTRL_CROSS;break;
    case 9:assert(ds_len==11&&ds_wire[1]==1&&ds_wire[6]==8);c->buttons=SCE_CTRL_CROSS;break;
    case 10:
        assert(ds_wire[6]==0x28&&service_us==4000u);
        inbound(0x79,(u8[]){0x43,5},2);break;
    case 11:
        assert(feat_len==42&&feature[0]==0xa3&&feature[1]==5);
        assert(ds_len==79&&ds_wire[1]==17);
        dump_packet(feature,feat_len);
        inbound(0x7a,(u8[]){0xa2,0x11,0,0,0,0,0,0,0,0x21,0x42,0x63,0,0},14);
        assert(dispatch(DS_STATUS,0,0)==0x1214263);
        break;
    case 12:inbound(0x79,(u8[]){0x4b,5,10,0},4);break;
    case 13:assert(feat_len==11);inbound(0x79,(u8[]){0x43,0xff},2);break;
    case 14:assert(feat_len==1&&feature[0]==2);break;
    // Edit L2 during play. Neither typing nor confirming with START resumes the game.
    case 18:c->buttons=SCE_CTRL_SELECT|SCE_CTRL_START;break;
    case 22:case 46:c->buttons=SCE_CTRL_CIRCLE;break;
    case 24:case 28:c->buttons=SCE_CTRL_CROSS;break;
    case 26:c->buttons=SCE_CTRL_DOWN;break;
    case 37:case 49:c->buttons=SCE_CTRL_START;break;
    case 40:c->buttons=SCE_CTRL_SQUARE;break;
    case 42:c->buttons=SCE_CTRL_RIGHT;break;
    case 43:c->buttons=SCE_CTRL_CROSS;break; // Choose an icon without leaking the press.
    case 44:c->buttons=SCE_CTRL_TRIANGLE;break;
    case 86:c->buttons=SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER;break;
    case 87:assert(ds_wire[9]==12 && ds_wire[11]==255 && ds_wire[12]==255);break;
    case 90:c->buttons=0x8000|0x10|0x20;c->rx=255;break;
    case 91:
        assert(ds_wire[0]==0xa1 && ds_wire[1]==17 && ds_wire[6]==255);
        assert(ds_wire[8]==0x11 && ds_wire[9]==3 && (ds_wire[10]&3)==3);
        assert(!ds_wire[11]&&!ds_wire[12]);
        assert(ds_wire[16]+256*ds_wire[17]==916 && ds_wire[25]==32);
        assert(ds_wire[33]==8 && ds_wire[38]==2&&ds_wire[42]==3);
        dump_packet(ds_wire,ds_len);break;
    case 92:
        assert(ds_wire[8]==8&&!ds_wire[9]&&!(ds_wire[10]&3));
        assert((ds_wire[38]&128)&&(ds_wire[42]&128));break;
    case 93:
        assert(!dispatch(DS_FINGERS|(generation<<8),SOFT_PS,8u<<28));
        assert(dispatch(POLL,poll_word(8u<<16,generation),CENTER)>=0);
        assert(!pad.extra.f[0]&&pad.extra.f[1]==8u<<28&&!staged_mask);
        break;
    case 94:
        old_epoch=generation;
        next_ev=(SceBtEvent){6,123,0x45};service(clock_us);
        assert(!pad.armed && !pad.proto.extended && !staged_mask);break;
    case 97:join();break;
    case 105:
        assert(pad.ds&&pad.armed&&ds_len==11);
        assert(dispatch(DS_FINGERS|(old_epoch<<8),SOFT_PS,0)==-10);
        assert(!pad.extra.f[0]);break;
    default:break;
    }
    if(frame>=110)c->buttons=9;
    return 1;
}
int main(void){
    check_sdp();
    UI u={.launch=1,.prefs=defaults};
    edit(&u,SCE_CTRL_UP);assert(u.row==LANGUAGE&&u.prefs.item[LANGUAGE]==ENGLISH);
    edit(&u,SCE_CTRL_CROSS);assert(u.prefs.item[LANGUAGE]==RUSSIAN);
    edit(&u,SCE_CTRL_UP);assert(u.row==THEME);
    assert(u.prefs.item[THEME]==CLASSIC_THEME);
    edit(&u,SCE_CTRL_RIGHT);assert(u.prefs.item[THEME]==VITA_PREVIEW);
    edit(&u,SCE_CTRL_LEFT);assert(u.prefs.item[THEME]==CLASSIC_THEME);
    edit(&u,SCE_CTRL_SQUARE);assert(u.prefs.item[LANGUAGE]==RUSSIAN && u.prefs.item[THEME]==CLASSIC_THEME);
    edit(&u,SCE_CTRL_DOWN);assert(u.row==LANGUAGE);
    edit(&u,SCE_CTRL_RTRIGGER);assert(u.prefs.ds);
    edit(&u,SCE_CTRL_LTRIGGER);assert(u.prefs.gyro);
    u.launch=0;u.menu=true;
    edit(&u,SCE_CTRL_LEFT);assert(u.prefs.item[LANGUAGE]==ENGLISH&&u.prefs.gyro);
    edit(&u,SCE_CTRL_DOWN);assert(u.row==0);
    edit(&u,SCE_CTRL_RTRIGGER);assert(u.prefs.ds);
    lookup=resolve_addr;bt_lock=enter_lock;bt_unlock=exit_lock;write_l2=fake_send;
    us=0xfffe0000u;
    assert(!run_app());
    assert(armed==2&&exited==1&&cleanup==1);
    puts("OK DS4 session: basic, extended, gyro, two fingers, PS + click, triggers, output RGB, link change and exit");
}
