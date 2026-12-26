// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// One-time migration for a 1.0.0 launcher which returned OLD_LIB and exited.
// Never authorize a recovery from a marker alone, or from a new boot alone.
#define OLD_GUARD "CroPad/CRPD00365/1.0.0\n"
#define OLD_BACKUP SESSION_DIR "/CroPad-100-oldlib.bak"
#define OLD_LOG "ux0:data/CroPad-1.0.0.log"
#define ALT_LOG "uma0:data/CroPad-1.0.0.log"
typedef unsigned long long Stamp;
static bool stamp_number(char **cursor,Stamp *result){
    char *start=*cursor,*s=start;
    Stamp value=0;
    while(*s>='0'&&*s<='9'){
        if(s-start>=18)return false;
        value=value*10+(*s++-'0');
    }
    if(s==start||*s!=' '||!value)return false;
    *cursor=s+1;*result=value;
    return true;
}
static bool oldlib_trace(char *text,Stamp now){
    static const char *steps[]={
        "SAFE GUARD_CREATE BEGIN 0x00000000 detail=0x00000000",
        "SAFE GUARD_CREATE OK 0x00000000 detail=0x00000000",
        "SAFE DRIVER_LOAD BEGIN 0x00000000 detail=0x00000000",
        "SAFE DRIVER_LOAD OK 0x",
        "SAFE DRIVER_START BEGIN 0x00000000 detail=0x00000000",
        "SAFE DRIVER_START ERROR 0x8002D013 detail=0x00000000",
        "SAFE TOUCH_STOP BEGIN 0x00000000 detail=0x00000000",
        "SAFE TOUCH_STOP OK 0x",
        "SAFE EXIT OK 0x00000000 detail=0x00000000"
    };
    enum {DONE=sizeof steps/sizeof steps[0]};
    unsigned step=0;
    Stamp id=0,previous=0;
    while(*text){
        char *end=strchr(text,'\n');
        if(!end)return false;
        *end=0;
        char *line=text;
        text=end+1;
        if(!*line)continue;
        Stamp launch,time;
        if(!stamp_number(&line,&launch)||!stamp_number(&line,&time)||time<launch)return false;
        if(!strcmp(line,steps[0])){step=0;id=launch;previous=0;}
        if(!id)continue;
        if(step==DONE){
            // A later blocked opening is harmless. Reject a newer launch attempt.
            if(launch==id||strncmp(line,"SAFE ",5)||strstr(line,"GUARD_CREATE")||
               strstr(line,"DRIVER_")||strstr(line,"LOAD_EXEC")||strstr(line,"GUARD_CHECK OK"))
                return false;
            continue;
        }
        if(launch!=id||time<=previous)return false;
        previous=time;
        if(step==3||step==7){
            size_t prefix=strlen(steps[step]);
            if(strncmp(line,steps[step],prefix))return false;
            const char *hex=line+prefix;
            if(strspn(hex,"0123456789ABCDEF")!=8||hex[0]>'7'||
               strcmp(hex+8," detail=0x00000000"))return false;
        }else if(strcmp(line,steps[step]))return false;
        ++step;
    }
    // A lower monotonic uptime proves this is not the failed boot.
    return step==DONE&&now>0&&now<previous;
}
static bool old_guard_match(void){
    char buf[sizeof OLD_GUARD];
    int fd=sceIoOpen(SESSION_PATH,SCE_O_RDONLY,0);
    if(fd<0)return false;
    int n=sceIoRead(fd,buf,sizeof buf);
    return sceIoClose(fd)==0&&n==(int)sizeof OLD_GUARD-1&&!memcmp(buf,OLD_GUARD,n);
}
static bool recover_100(Stamp now){
    static char records[320*1024+1];
    SceIoStat st={0};
    if(!old_guard_match()||sceIoGetstat(OLD_BACKUP,&st)!=IO_NOT_FOUND)return false;
    const char *path=OLD_LOG;
    int rc=sceIoGetstat(path,&st);
    if(rc==IO_NOT_FOUND){path=ALT_LOG;rc=sceIoGetstat(path,&st);}
    if(rc<0||!SCE_S_ISREG(st.st_mode)||st.st_size<=0||st.st_size>320*1024)return false;
    int fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if(fd<0)return false;
    int n=sceIoRead(fd,records,(int)st.st_size);
    int closed=sceIoClose(fd);
    if(closed<0||n!=st.st_size||memchr(records,0,n))return false;
    records[n]=0;
    if(!oldlib_trace(records,now)||!old_guard_match())return false;
    if(sceIoRename(SESSION_PATH,OLD_BACKUP)<0)return false;
    return sceIoSync("ux0:",0)>=0;
}
