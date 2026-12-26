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
#define sceIoOpen open
#define sceIoClose close
#define sceIoRead read
#define sceIoSyncByFd(fd,flags) fsync(fd)
#define sceIoSync(dev,flags) (-1)
#define SCE_O_RDONLY O_RDONLY
#define SCE_O_WRONLY O_WRONLY
#define SCE_O_CREAT O_CREAT
#define SCE_O_TRUNC O_TRUNC
#define IO_NOT_FOUND (-ENOENT)
#define TAG_MODE 0600
static int fail;
static int sceIoRemove(const char *p){return unlink(p)?-errno:0;}
static int sceIoRename(const char *a,const char *b){
    if(fail==2 && strstr(a,".new"))return -1;
    return rename(a,b);
}
static int sceIoWrite(int fd,const void *x,int n){return write(fd,x,fail==1?n-1:n);}
#include "pc_store.h"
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
    PC a={0xff443322u,0xaabbu,0},b={77,88,1};
    assert(!valid_pc(load_pc())&&save_pc(a)&&same_pc(load_pc(),a));
    u8 raw[HOST_LEN];encode_pc(raw,a);
    for(int k=0;k<HOST_LEN;k++){
        raw[k]^=1;assert(!valid_pc(decode_pc(raw,HOST_LEN)));raw[k]^=1;
        assert(!valid_pc(decode_pc(raw,k)));
    }
    fail=1;assert(!save_pc(b)&&same_pc(load_pc(),a));
    fail=2;assert(!save_pc(b)&&same_pc(load_pc(),a));
    fail=0;assert(!rename(PC_FILE,PC_BACK)&&same_pc(load_pc(),a));
    assert(save_pc(b)&&same_pc(load_pc(),b));
    assert(save_pc((PC){0})&&!valid_pc(load_pc()));
    assert(!rmdir("ux0:data")&&!chdir("/")&&!rmdir(path));
    puts("OK host cache integrity, corrupt and short records, failed rename, rollback, profile change, forget");
}
