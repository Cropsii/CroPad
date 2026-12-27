// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "labels.h"

// The app stores printable ASCII and Russian in UTF-8. Both alphabets fit
// one UTF-16 code unit. Do not truncate or commit unsupported IME text.
static inline bool ime_decode(Caption *dst, const u16 *src, unsigned caret, u8 *offset) {
    Caption text={0};
    unsigned bytes=0;
    for (unsigned j=0;j<=LABEL_LENGTH;j++) {
        unsigned ch=src[j];
        if (!ch) {
            *dst=text;
            if (caret>=j) *offset=bytes;
            return true;
        }
        if (j==LABEL_LENGTH) return false;
        if (caret==j) *offset=bytes;
        if (ch>=32 && ch<=126) text.s[bytes++]=ch;
        else if (ch==0x401 || ch==0x451 || (ch>=0x410 && ch<=0x44f)) {
            text.s[bytes++]=0xc0|(ch>>6);
            text.s[bytes++]=0x80|(ch&63);
        } else return false;
    }
    return false;
}
static inline void ime_encode(u16 *dst,const Caption *src) {
    const u8 *p=(const u8 *)src->s;
    while (*p) {
        unsigned c=*p++;
        if(c>=0xc0) c=((c&31)<<6)|(*p++&63);
        *dst++=c;
    }
    *dst=0;
}

#if defined(CROPAD_PAF) || defined(IME_TEST)
#ifndef IME_TEST
#include <psp2/libime.h>
#include <psp2/sysmodule.h>
#endif
// Keep all system-owned pointers valid until sceImeClose. The renderer
// only sees the draft and caret, never a pointer into the IME work area.
static struct {
    u32 work[SCE_IME_WORK_BUFFER_SIZE/sizeof(u32)];
    u16 initial[LABEL_LENGTH+1], output[SCE_IME_MAX_TEXT_LENGTH+SCE_IME_MAX_PREEDIT_LENGTH+1];
    unsigned caret;
    int decision;
    bool changed,loaded,active;
} ime;
static void ime_event(void *arg,const SceImeEventData *event) {
    (void)arg;
    switch(event->id) {
    case SCE_IME_EVENT_UPDATE_TEXT:
        if (event->param.text.str && event->param.text.str!=ime.output) {
            for(unsigned j=0;j<=LABEL_LENGTH;j++) {
                ime.output[j]=event->param.text.str[j];
                if (!ime.output[j]) break;
            }
        }
        ime.caret=event->param.text.caretIndex;
        ime.changed=true;
        break;
    case SCE_IME_EVENT_UPDATE_CARET:
        ime.caret=event->param.caretIndex;
        ime.changed=true;
        break;
    case SCE_IME_EVENT_PRESS_ENTER: ime.decision=1;break;
    case SCE_IME_EVENT_PRESS_CLOSE: ime.decision=-1;break;
    }
}
static void ime_start(LabelView *v) {
    if (ime.active || caption_length(&v->draft)<0) return;
    if (!ime.loaded && sceSysmoduleIsLoaded(SCE_SYSMODULE_IME)!=0) {
        if (sceSysmoduleLoadModule(SCE_SYSMODULE_IME)<0) return;
        ime.loaded=true;
    }
    SceImeParam param;
    sceImeParamInit(&param);
    memset(ime.work,0,sizeof ime.work);
    memset(ime.output,0,sizeof ime.output);
    ime_encode(ime.initial,&v->draft);
    ime_encode(ime.output,&v->draft);
    param.type=SCE_IME_TYPE_DEFAULT;
    param.supportedLanguages=SCE_IME_LANGUAGE_ENGLISH|SCE_IME_LANGUAGE_RUSSIAN;
    param.languagesForced=1;
    param.option=SCE_IME_OPTION_NO_ASSISTANCE;
    param.initialText=ime.initial;
    param.inputTextBuffer=ime.output;
    param.maxTextLength=LABEL_LENGTH;
    param.handler=ime_event;
    param.work=ime.work;
    ime.decision=0;
    ime.caret=caption_length(&v->draft);
    ime.changed=false;
    if (sceImeOpen(&param)<0) return;
    v->native=ime.active=true;
    v->invalid=false;
    v->caret_byte=strlen(v->draft.s);
}
static void ime_stop(LabelView *v) {
    if (ime.active) sceImeClose();
    v->native=v->invalid=ime.active=false;
}
static void ime_finish(LabelView *v) {
    ime_stop(v);
    if (ime.loaded) sceSysmoduleUnloadModule(SCE_SYSMODULE_IME);
    ime.loaded=false;
}
// 0 = continue editing, 1 = commit, -1 = cancel. If the system keyboard
// stops responding, cancel without changing the saved caption.
static int ime_step(LabelView *v,bool done,bool cancel) {
    if (sceImeUpdate()<0) {
        ime_stop(v);
        return -1;
    }
    if (ime.changed) {
        ime.changed=false;
        u8 offset=0;
        v->invalid=!ime_decode(&v->draft,ime.output,ime.caret,&offset);
        if (!v->invalid) v->caret_byte=offset;
    }
    int result=cancel ? -1 : ime.decision ? ime.decision : done ? 1 : 0;
    if (result>0 && v->invalid) { ime.decision=0; return 0; }
    if (result) ime_stop(v);
    return result;
}
#else
static void ime_start(LabelView *v) { (void)v; }
static void ime_stop(LabelView *v) { v->native=false; }
static void ime_finish(LabelView *v) { ime_stop(v); }
static int ime_step(LabelView *v,bool done,bool cancel) { (void)v;return cancel ? -1 : done; }
#endif
