// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "settings.h"

#define PREF_FILE "ux0:data/CroPad.cfg"
#define PREF_TEMP PREF_FILE ".new"
#define PREF_BACK PREF_FILE ".bak"

static bool read_prefs(const char *path,Prefs *out) {
    int fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if(fd<0)return false;
    u8 buf[CFG_SIZE+1];
    int n=sceIoRead(fd,buf,sizeof buf);
    return sceIoClose(fd)>=0 && unpack_prefs(out,buf,n);
}
static Prefs load_prefs(void){
    Prefs p=defaults;
    if(!read_prefs(PREF_FILE,&p) && read_prefs(PREF_BACK,&p))
        p.item[THEME]=CLASSIC_THEME; // Never launch a renderer from a backup.
    return p;
}
// A trial must not truncate user settings if the card is full or read-only.
static bool store_prefs(Prefs p){
    Prefs current=load_prefs();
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
    if(n!=CFG_SIZE || sync<0 || rc<0 || !read_prefs(PREF_TEMP,&copy) ||
       memcmp(&copy,&p,sizeof p))return false;
    bool replace=read_prefs(PREF_FILE,&copy);
    rc=sceIoRemove(replace ? PREF_BACK : PREF_FILE);
    if(rc<0 && rc!=IO_NOT_FOUND)return false;
    if(replace && sceIoRename(PREF_FILE,PREF_BACK)<0)return false;
    if(sceIoRename(PREF_TEMP,PREF_FILE)<0){
        if(replace)sceIoRename(PREF_BACK,PREF_FILE);
        return false;
    }
    return true;
}
