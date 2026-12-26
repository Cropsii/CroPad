// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "labels.h"

#define LABEL_FILE "ux0:data/CroPad.labels"
#define LABEL_TEMP LABEL_FILE ".new"
#define LABEL_BACK LABEL_FILE ".bak"

// CPL2 appends seven layout bytes before the checksum. CPL1 defaults to no swaps.
enum { CPL1_SIZE=4+1+GAME_SLOTS*(LABEL_BUTTONS+1)*(sizeof(Caption)+1)+1 };
_Static_assert(sizeof(LabelBank)+5==CPL1_SIZE+GAME_SLOTS+1,
               "unexpected label padding");
enum { LABEL_SIZE=4+sizeof(LabelBank)+1 };
static bool read_labels(const char *path, LabelBank *bank) {
    int fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if (fd<0) return false;
    u8 data[LABEL_SIZE+1];
    int n=sceIoRead(fd,data,sizeof data);
    if (sceIoClose(fd)<0) return false;
    if (!(n==LABEL_SIZE && !memcmp(data,"CPL2",4)) &&
        !(n==CPL1_SIZE && !memcmp(data,"CPL1",4))) return false;
    if (data[n-1]!=cfg_check(data,n-1)) return false;
    LabelBank copy={0};
    memcpy(&copy,data+4,n-5);
    for (int i=0;i<=GAME_SLOTS;i++) if (copy.swaps[i]>SWAP_BOTH) return false;
    if (copy.slot>GAME_SLOTS) return false;
    for (int i=0;i<GAME_SLOTS;i++) {
        const GameLabels *g=&copy.games[i];
        if (caption_length(&g->name)<0 || g->active_item>1) return false;
        for (int j=0;j<LABEL_BUTTONS;j++)
            if (caption_length(&g->action[j])<0 || g->icon[j]>=ICON_COUNT) return false;
    }
    *bank=copy;
    return true;
}
static void load_labels(LabelBank *bank) {
    if (!read_labels(LABEL_FILE,bank) && !read_labels(LABEL_BACK,bank)) *bank=initial_labels;
}
static bool store_labels(const LabelBank *bank) {
    LabelBank copy;
    bool replace=read_labels(LABEL_FILE,&copy);
    if (replace && !memcmp(bank,&copy,sizeof copy)) return true;
    u8 data[LABEL_SIZE];
    memcpy(data,"CPL2",4);
    memcpy(data+4,bank,sizeof *bank);
    data[LABEL_SIZE-1]=cfg_check(data,LABEL_SIZE-1);
    int fd=sceIoOpen(LABEL_TEMP,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,TAG_MODE);
    if (fd<0) return false;
    int n=sceIoWrite(fd,data,sizeof data);
    int sync=sceIoSyncByFd(fd,0);
    int closed=sceIoClose(fd);
    if (sync<0) sync=sceIoSync("ux0:",0);
    if (n!=LABEL_SIZE || sync<0 || closed<0 || !read_labels(LABEL_TEMP,&copy) ||
        memcmp(bank,&copy,sizeof copy)) return false;
    int rc=sceIoRemove(replace ? LABEL_BACK : LABEL_FILE);
    if (rc<0 && rc!=IO_NOT_FOUND) return false;
    if (replace && sceIoRename(LABEL_FILE,LABEL_BACK)<0) return false;
    if (sceIoRename(LABEL_TEMP,LABEL_FILE)<0) {
        if (replace) sceIoRename(LABEL_BACK,LABEL_FILE);
        return false;
    }
    return true;
}
