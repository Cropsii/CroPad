// SPDX-License-Identifier: GPL-3.0-or-later
#define IME_TEST
#include <stdio.h>
#include <assert.h>
#include "labels.h"
enum { SCE_IME_WORK_BUFFER_SIZE=20480, SCE_IME_MAX_TEXT_LENGTH=2048, SCE_IME_MAX_PREEDIT_LENGTH=30,
       SCE_IME_EVENT_UPDATE_TEXT=1,SCE_IME_EVENT_UPDATE_CARET,SCE_IME_EVENT_PRESS_ENTER,
       SCE_IME_EVENT_PRESS_CLOSE,SCE_SYSMODULE_IME,SCE_IME_TYPE_DEFAULT,
       SCE_IME_LANGUAGE_ENGLISH=4,SCE_IME_LANGUAGE_RUSSIAN=1024,SCE_IME_OPTION_NO_ASSISTANCE=4 };
typedef struct {
    unsigned id;
    union { struct { unsigned caretIndex;u16 *str; } text; unsigned caretIndex; } param;
} SceImeEventData;
typedef struct {
    int type,supportedLanguages,languagesForced,option,maxTextLength;
    u16 *initialText,*inputTextBuffer;
    void *work;
    void (*handler)(void *,const SceImeEventData *);
} SceImeParam;
static int loads,closes,open_error,update_error;
static void sceImeParamInit(SceImeParam *p){*p=(SceImeParam){0};}
static int sceSysmoduleIsLoaded(int id){assert(id==SCE_SYSMODULE_IME);return loads ? 0 : -1;}
static int sceSysmoduleLoadModule(int id){assert(id==SCE_SYSMODULE_IME);loads++;return 0;}
static int sceSysmoduleUnloadModule(int id){assert(id==SCE_SYSMODULE_IME);loads--;return 0;}
static int sceImeOpen(SceImeParam *p){
    assert(p->handler && p->work && p->maxTextLength==LABEL_LENGTH && p->initialText!=p->inputTextBuffer);
    return open_error;
}
static int sceImeClose(void){closes++;return 0;}
static int sceImeUpdate(void){return update_error;}
#include "vita_ime.h"
int main(void) {
    LabelView v={.draft={"Ёж Jump 7"}};
    u16 wide[LABEL_LENGTH+2]={0};
    Caption out={0};u8 offset=0;
    ime_encode(wide,&v.draft);
    assert(wide[0]==0x401 && wide[1]==0x436);
    assert(ime_decode(&out,wide,2,&offset) && offset==4 && !strcmp(out.s,v.draft.s));
    for(int j=0;j<=LABEL_LENGTH;j++)wide[j]=0x451;
    assert(!ime_decode(&out,wide,0,&offset));
    wide[LABEL_LENGTH]=0;
    assert(ime_decode(&out,wide,12,&offset) && offset==24 && caption_length(&out)==12);
    open_error=-1;
    ime_start(&v);assert(!v.native);
    open_error=0;
    ime_start(&v);assert(v.native && loads==1);
    ime.output[0]=0xd800;
    ime_event(NULL,&(SceImeEventData){.id=SCE_IME_EVENT_UPDATE_TEXT});
    assert(!ime_step(&v,true,false) && v.invalid && !strcmp(v.draft.s,"Ёж Jump 7"));
    ime_encode(ime.output,&(Caption){"Огонь"});
    ime_event(NULL,&(SceImeEventData){.id=SCE_IME_EVENT_UPDATE_TEXT,.param.text.caretIndex=5});
    assert(!ime_step(&v,false,false) && !v.invalid && v.caret_byte==10 && !strcmp(v.draft.s,"Огонь"));
    ime_event(NULL,&(SceImeEventData){.id=SCE_IME_EVENT_PRESS_ENTER});
    assert(ime_step(&v,false,false)==1 && !v.native && closes==1);
    ime_start(&v);
    ime_event(NULL,&(SceImeEventData){.id=SCE_IME_EVENT_PRESS_CLOSE});
    assert(ime_step(&v,false,false)==-1 && !v.native && closes==2);
    ime_start(&v);update_error=-1;
    assert(ime_step(&v,false,false)==-1 && !v.native && closes==3);
    ime_finish(&v);assert(!loads && closes==3);
    puts("OK simulated SceIme, Cyrillic/ASCII, caret, length limit, enter, cancel and update error");
}
