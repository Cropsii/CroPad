// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pc.h"
#if defined(APP_SIM) && !defined(REAL_STORAGE)
static PC mock_pc;
static PC load_pc(void){return mock_pc;}
static bool save_pc(PC pc){mock_pc=pc;return true;}
#else
#define PC_FILE "ux0:data/CroPad.host"
#define PC_TEMP PC_FILE ".new"
#define PC_BACK PC_FILE ".bak"
static PC read_pc(const char *path){
    u8 x[HOST_LEN+1];
    int fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if(fd<0)return (PC){0};
    int n=sceIoRead(fd,x,sizeof x);
    sceIoClose(fd);
    return decode_pc(x,n);
}
static PC load_pc(void){
    PC pc=read_pc(PC_FILE);
    return valid_pc(pc)?pc:read_pc(PC_BACK);
}
static bool remove_pc_file(const char *path){
    int rc=sceIoRemove(path);
    return rc>=0||rc==IO_NOT_FOUND;
}
static bool save_pc(PC pc){
    if(!valid_pc(pc)){
        bool a=remove_pc_file(PC_TEMP), b=remove_pc_file(PC_BACK);
        return a && b && remove_pc_file(PC_FILE);
    }
    if(same_pc(pc,read_pc(PC_FILE)))return true;
    u8 x[HOST_LEN];encode_pc(x,pc);
    int fd=sceIoOpen(PC_TEMP,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,TAG_MODE);
    if(fd<0)return false;
    int n=sceIoWrite(fd,x,sizeof x);
    int sync=sceIoSyncByFd(fd,0);
    int closed=sceIoClose(fd);
    if(sync<0)sync=sceIoSync("ux0:",0);
    if(n!=HOST_LEN||sync<0||closed<0||!same_pc(pc,read_pc(PC_TEMP))){
        remove_pc_file(PC_TEMP);return false;
    }
    bool replace=valid_pc(read_pc(PC_FILE));
    if(replace){
        if(!remove_pc_file(PC_BACK)||sceIoRename(PC_FILE,PC_BACK)<0)return false;
    }else if(!remove_pc_file(PC_FILE))return false;
    if(sceIoRename(PC_TEMP,PC_FILE)<0){
        if(replace)sceIoRename(PC_BACK,PC_FILE);
        return false;
    }
    if(!same_pc(pc,read_pc(PC_FILE)))return false;
    remove_pc_file(PC_BACK);
    return true;
}
#endif
