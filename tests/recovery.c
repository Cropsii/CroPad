#define _DARWIN_C_SOURCE 1
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <assert.h>
#include "pad.h"
#include <string.h>
#define SESSION_PATH "ux0:data/CroPad-024-running"
#define SESSION_DIR "ux0:data"
#define SCE_O_RDONLY O_RDONLY
#define IO_NOT_FOUND (-ENOENT)
typedef struct stat SceIoStat;
#define sceIoGetstat(p,s) (stat(p,s)==0?0:-errno)
#define sceIoOpen open
#define sceIoClose close
#define sceIoRead read
#define sceIoSync(a,b) 0
#define sceIoRename rename
#define SCE_S_ISREG S_ISREG
#include "version.h"
#include "recovery.h"
static const char rows[]=
"100 101 SAFE GUARD_CREATE BEGIN 0x00000000 detail=0x00000000\n"
"100 102 SAFE GUARD_CREATE OK 0x00000000 detail=0x00000000\n"
"100 103 SAFE DRIVER_LOAD BEGIN 0x00000000 detail=0x00000000\n"
"100 104 SAFE DRIVER_LOAD OK 0x40000000 detail=0x00000000\n"
"100 105 SAFE DRIVER_START BEGIN 0x00000000 detail=0x00000000\n"
"100 106 SAFE DRIVER_START ERROR 0x8002D013 detail=0x00000000\n"
"100 107 SAFE TOUCH_STOP BEGIN 0x00000000 detail=0x00000000\n"
"100 108 SAFE TOUCH_STOP OK 0x00000001 detail=0x00000000\n"
"100 109 SAFE EXIT OK 0x00000000 detail=0x00000000\n";
static void write_file(const char *path,const char *data){
    FILE *f=fopen(path,"wb");assert(f&&fputs(data,f)>=0&&!fclose(f));
}
int main(int argc,char **argv){
    char buffer[327681]={0};
    if(argc>1){
        FILE *f=fopen(argv[1],"rb"); assert(f&&fread(buffer,1,sizeof buffer-1,f)>0);fclose(f);
    }else strcpy(buffer,rows);
    char path[]="/tmp/cropad-recovery-XXXXXX";
    assert(mkdtemp(path)&&!chdir(path)&&!mkdir(SESSION_DIR,0700));
    write_file(OLD_LOG,buffer);
    write_file(SESSION_PATH,"CroPad/CRPD00365/" CROPAD_VERSION "\n");
    assert(!recover_100(1));
    write_file(SESSION_PATH,OLD_GUARD);
    assert(!recover_100(99999999999ull));
    assert(recover_100(1)&&access(SESSION_PATH,F_OK)&&!access(OLD_BACKUP,F_OK));
    assert(!rename(OLD_BACKUP,SESSION_PATH));
    char bad[2048];
    strcpy(bad,rows);strstr(bad,"8002D013")[7]='4';
    write_file(OLD_LOG,bad);assert(!recover_100(1));
    strcpy(bad,rows);*strstr(bad,"100 109")=0;
    write_file(OLD_LOG,bad);assert(!recover_100(1));
    strcpy(bad,rows);strcat(bad,"200 201 LIVE MAIN BEGIN 0x00000000 detail=0x00000000\n");
    write_file(OLD_LOG,bad);assert(!recover_100(1));
    assert(!unlink(OLD_LOG)&&!unlink(SESSION_PATH)&&!rmdir(SESSION_DIR)&&!chdir("/")&&!rmdir(path));
    puts("OK OLD_LIB migration, archive, mismatched marker, same boot, crash and unrelated errors");
}
