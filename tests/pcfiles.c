// SPDX-License-Identifier: GPL-3.0-or-later
#define _DARWIN_C_SOURCE 1
#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include "settings.h"
static int fail;
static int sceIoOpen(const char *path,int flags,int mode){
    if(fail==4 && flags==O_RDONLY)return -EIO;
    int fd=open(path,flags,mode);
    return fd<0 ? -errno : fd;
}
static int sceIoClose(int fd){
    int rc=close(fd);
    return fail==6 ? -EIO : rc;
}
static int sceIoRead(int fd,void *buf,int n){
    if(fail==5)return -EIO;
    return read(fd,buf,fail==7 && n>3 ? 3 : n);
}
#define sceIoSyncByFd(fd,flags) (fail==3 ? -EIO : fsync(fd))
#define sceIoSync(dev,flags) (-1)
#define SCE_O_RDONLY O_RDONLY
#define SCE_O_WRONLY O_WRONLY
#define SCE_O_CREAT O_CREAT
#define SCE_O_TRUNC O_TRUNC
#define IO_NOT_FOUND (-ENOENT)
#define TAG_MODE 0600
static int sceIoRemove(const char *p){return unlink(p)?-errno:0;}
static int sceIoRename(const char *a,const char *b){
    if(fail==2 && strstr(a,".new"))return -1;
    return rename(a,b);
}
static int sceIoWrite(int fd,const void *x,int n){return write(fd,x,fail==1?n-1:n);}
#include "pc_store.h"
#include "label_store.h"
#include "prefs_store.h"

static void test_prefs_store(void){
    Prefs a=defaults,b=defaults;
    a.item[THEME]=VITA_THEME;a.item[LANGUAGE]=RUSSIAN;
    a.ds=a.gyro=1;a.wave=WAVE_STILL|11;
    b.item[RATE]=2;
    assert(store_prefs(a));
    for(int f=1;f<=6;f++){
        fail=f;assert(!store_prefs(b));
        fail=0;Prefs saved=load_prefs();assert(!memcmp(&saved,&a,sizeof a));
    }
    // Never persist fallback values over the unreadable file on exit.
    fail=5;Prefs temporary=load_prefs();fail=0;
    assert(!store_prefs(temporary));
    fail=7;Prefs saved=load_prefs();fail=0;
    assert(!memcmp(&saved,&a,sizeof a) && store_prefs(b));
    assert(!truncate(PREF_FILE,6));
    saved=load_prefs();a.item[THEME]=CLASSIC_THEME;
    assert(!memcmp(&saved,&a,sizeof a));
    assert(store_prefs(b));
    saved=load_prefs();assert(!memcmp(&saved,&b,sizeof b));
    assert(!unlink(PREF_FILE) && !unlink(PREF_BACK));
    puts("OK prefs preserve theme, language, layout and waves on short reads, I/O errors, failed rename and rollback");
}

static void test_label_store(void) {
    LabelBank a, b;
    load_labels(&a);
    assert(!a.slot && !strcmp(a.games[0].name.s,"Isaac"));
    a.slot=GAME_SLOTS;
    strcpy(a.games[GAME_SLOTS-1].action[LABEL_L].s,"Бомба");
    a.games[GAME_SLOTS-1].icon[LABEL_L]=ICON_BOMB;
    // A real CPL1 has no layout bytes. Upgrade in place without losing captions.
    u8 legacy[CPL1_SIZE]={'C','P','L','1'};
    memcpy(legacy+4,&a,CPL1_SIZE-5);
    legacy[CPL1_SIZE-1]=cfg_check(legacy,CPL1_SIZE-1);
    FILE *old=fopen(LABEL_FILE,"wb");
    assert(old && fwrite(legacy,1,sizeof legacy,old)==sizeof legacy && !fclose(old));
    load_labels(&b);
    assert(!memcmp(&a,&b,sizeof a));
    a.swaps[GAME_SLOTS]=SWAP_BOTH;
    a.swaps[0]=SWAP_R;
    assert(store_labels(&a));
    b=a;
    b.slot=2;
    b.games[1].icon[LABEL_R2]=ICON_COUNT-1;
    for (int f=1;f<=6;f++) {
        fail=f;
        assert(!store_labels(&b));
        fail=0;
        LabelBank saved;
        load_labels(&saved);
        assert(!memcmp(&saved,&a,sizeof a));
    }
    fail=5;LabelBank temporary;load_labels(&temporary);fail=0;
    assert(!store_labels(&temporary));
    fail=7;load_labels(&temporary);fail=0;
    assert(!memcmp(&temporary,&a,sizeof a));
    assert(store_labels(&b));
    LabelBank saved;
    load_labels(&saved);
    assert(!memcmp(&saved,&b,sizeof b));
    // Even correctly checksummed files with invalid slots, icons or UTF-8 are rejected.
    for (int i=0;i<5;i++) {
        LabelBank bad=b;
        if (i==0) bad.slot=GAME_SLOTS+1;
        if (i==1) bad.games[0].icon[LABEL_L]=ICON_COUNT;
        if (i==2) memset(bad.games[2].name.s,'a',sizeof(Caption));
        if (i==3) bad.games[2].action[2].s[0]=(char)0xd1;
        if (i==4) bad.swaps[0]=4;
        assert(!store_labels(&bad));
    }
    FILE *f=fopen(LABEL_FILE,"wb");
    assert(f && fputs("partial",f)>=0 && !fclose(f));
    load_labels(&saved);
    assert(!memcmp(&saved,&a,sizeof a));
    assert(!unlink(LABEL_FILE) && !unlink(LABEL_BACK) && !unlink(LABEL_TEMP));
    puts("OK label bank, validated UTF-8 and indices, failed writes, rollback and backup");
}
int main(int argc,char **argv){
    if(argc==2){
        FILE *f=fopen(argv[1],"rb");assert(f);
        u8 buf[CFG_SIZE+1];int n=fread(buf,1,sizeof buf,f);fclose(f);
        Prefs p=defaults;assert(unpack_prefs(&p,buf,n));
        assert(p.item[0]==FRONT&&p.item[1]==REAR&&p.item[2]==REAR&&p.item[3]==REAR);
        puts("OK supplied CPD1 settings loaded without modification");
    }
    char path[]="/tmp/cp140.XXXXXX";
    assert(mkdtemp(path)&&!chdir(path)&&!mkdir("ux0:data",0700));
    test_prefs_store();
    test_label_store();
    PC a={0xff443322u,0xaabbu,0},b={77,88,1};
    assert(!valid_pc(load_pc())&&save_pc(a)&&same_pc(load_pc(),a));
    u8 raw[HOST_LEN];encode_pc(raw,a);
    for(int k=0;k<HOST_LEN;k++){
        raw[k]^=1;assert(!valid_pc(decode_pc(raw,HOST_LEN)));raw[k]^=1;
        assert(!valid_pc(decode_pc(raw,k)));
    }
    for(int f=1;f<=6;f++){
        fail=f;assert(!save_pc(b));
        fail=0;assert(same_pc(load_pc(),a));
    }
    fail=7;assert(same_pc(load_pc(),a));
    fail=0;assert(!rename(PC_FILE,PC_BACK)&&same_pc(load_pc(),a));
    assert(save_pc(b)&&same_pc(load_pc(),b));
    assert(save_pc((PC){0})&&!valid_pc(load_pc()));
    assert(!rmdir("ux0:data")&&!chdir("/")&&!rmdir(path));
    puts("OK host cache integrity, corrupt and short records, failed rename, rollback, profile change, forget");
}
