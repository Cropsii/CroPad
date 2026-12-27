// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pad.h"

// Missing or malformed records can be replaced. A card I/O failure gives
// us no such permission. Keep the primary and its backup intact in that case.
static int read_record_file(const char *path,u8 *dst,int capacity){
    int fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if(fd<0)return fd==IO_NOT_FOUND ? 0 : -1;
    int used=0;
    while(used<capacity){
        int n=sceIoRead(fd,dst+used,capacity-used);
        if(!n)break;
        if(n<0 || n>capacity-used){used=-1;break;}
        used+=n;
    }
    return sceIoClose(fd)<0 ? -1 : used;
}
