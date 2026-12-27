// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "settings.h"
#include "record_file.h"

#define PREF_FILE "ux0:data/CroPad.cfg"
#define PREF_TEMP PREF_FILE ".new"
#define PREF_BACK PREF_FILE ".bak"

static int read_prefs(const char *path,Prefs *out) {
    u8 buf[CFG_SIZE+1];
    int n=read_record_file(path,buf,sizeof buf);
    return n<0 ? -1 : unpack_prefs(out,buf,n);
}
static bool prefs_read_error;
static Prefs load_prefs(void){
    Prefs p=defaults;
    int primary=read_prefs(PREF_FILE,&p);
    if(primary<0)primary=read_prefs(PREF_FILE,&p);
    prefs_read_error=primary<0;
    if(primary!=1){
        int backup=read_prefs(PREF_BACK,&p);
        if(backup<0)prefs_read_error=true;
        p.item[THEME]=CLASSIC_THEME; // Never launch a renderer from a backup.
    }
    return p;
}
// A trial must not truncate user settings if the card is full or read-only.
static bool store_prefs(Prefs p){
    if(prefs_read_error)return false;
    Prefs current=defaults;
    int replace=read_prefs(PREF_FILE,&current);
    if(replace<0)return false;
    if(!replace){
        if(read_prefs(PREF_BACK,&current)<0)return false;
        current.item[THEME]=CLASSIC_THEME;
    }
    if(!memcmp(&current,&p,sizeof p))return true;
    u8 data[CFG_SIZE];
    pack_prefs(data,p);
    int fd=sceIoOpen(PREF_TEMP,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,TAG_MODE);
    if(fd<0)return false;
    int n=sceIoWrite(fd,data,sizeof data);
    int sync=sceIoSyncByFd(fd,0);
    int rc=sceIoClose(fd);
    if(sync<0)sync=sceIoSync("ux0:",0);
    Prefs copy;
    if(n!=CFG_SIZE || sync<0 || rc<0 || read_prefs(PREF_TEMP,&copy)!=1 ||
       memcmp(&copy,&p,sizeof p))return false;
    rc=sceIoRemove(replace ? PREF_BACK : PREF_FILE);
    if(rc<0 && rc!=IO_NOT_FOUND)return false;
    if(replace && sceIoRename(PREF_FILE,PREF_BACK)<0)return false;
    if(sceIoRename(PREF_TEMP,PREF_FILE)<0){
        if(replace)sceIoRename(PREF_BACK,PREF_FILE);
        return false;
    }
    return true;
}
