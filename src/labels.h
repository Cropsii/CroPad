// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "settings.h"

// The first four entries use the same order as masks[] and the touch preferences.
enum { LABEL_L2, LABEL_R2, LABEL_L3, LABEL_R3, LABEL_L, LABEL_R, LABEL_BUTTONS };
enum { ICON_NONE, ICON_BOLT, ICON_BOMB, ICON_HEART, ICON_TARGET, ICON_SHIELD,
       ICON_KEY, ICON_CARD, ICON_SWORD };
enum { ICON_COLS=6, ICON_ROWS=4, ICON_PAGE=ICON_COLS*ICON_ROWS, ICON_PAGES=6,
       ICON_COUNT=1+ICON_PAGES*ICON_PAGE, ICON_X=29, ICON_Y=123, ICON_W=72, ICON_H=84 };
typedef struct { u8 id; const char *en,*ru; } IconEntry;
#define ICON(id,en,ru,...) {id,en,ru},
static const IconEntry icon_grid[]={
#include "icons.inc"
};
#undef ICON
_Static_assert(sizeof icon_grid/sizeof *icon_grid==ICON_COUNT-1 && ICON_COUNT<=256,
               "Icon pages must be full and fit in the saved icon byte");
static inline int icon_cell(u8 id) {
    for (int j=0;j<ICON_COUNT-1;j++) if (icon_grid[j].id==id) return j;
    return 0;
}
static inline int icon_row_at(int x,int y) {
    // Match the six icon cells in the label editor. Row zero is the game name.
    if (x<376 || x>=460 || y<175 || y>=175+47*LABEL_BUTTONS) return -1;
    return 1+(y-175)/47;
}
static inline int icon_at(int x,int y) {
    x-=ICON_X;y-=ICON_Y;
    if (x<0 || y<0 || x>=ICON_COLS*ICON_W || y>=ICON_ROWS*ICON_H) return -1;
    return y/ICON_H*ICON_COLS+x/ICON_W;
}
enum { GAME_SLOTS=6, LABEL_LENGTH=12, KEY_COLS=11, KEY_ROWS=4 };
typedef struct { char s[2*LABEL_LENGTH+1]; } Caption;
typedef struct {
    Caption name, action[LABEL_BUTTONS];
    u8 icon[LABEL_BUTTONS];
    u8 active_item; // Localized starter caption, replaced when the user types one.
} GameLabels;
enum { SWAP_L=1, SWAP_R=2, SWAP_BOTH=3 };
typedef struct {
    u8 slot;
    GameLabels games[GAME_SLOTS];
    u8 swaps[GAME_SLOTS+1]; // Slot zero is the independent layout without captions.
} LabelBank;

static inline u8 next_layout(u8 swaps,int direction) {
    // Standard -> both triggers -> right only -> left only -> standard.
    return (swaps+4-direction)%4;
}
// Keep touch filtering, key shortcuts and menu controls in Vita coordinates.
// Swap only the corresponding output bits, including simultaneous presses.
static inline u32 map_shoulders(u32 input, u8 swaps) {
    u32 changed=(input^(input>>2))&((u32)swaps<<4);
    return input^changed^(changed<<2);
}
// Captions belong to output buttons, even if they move between panel and case.
static inline int label_index(int position,u8 swaps) {
    if (position==LABEL_L2 || position==LABEL_R2)
        return swaps&(1<<position) ? LABEL_L+position : position;
    if (position==LABEL_L || position==LABEL_R)
        return swaps&(1<<(position-LABEL_L)) ? position-LABEL_L : position;
    return position;
}
static const LabelBank initial_labels = {
    .games = {{.name={"Isaac"}, .icon={[LABEL_L2]=ICON_BOLT}, .active_item=1}}
};

// The painter receives only a snapshot of the selected slot, never the editable bank.
typedef struct {
    GameLabels game;
    Caption draft;
    u8 slot, row, cursor, swaps;
    bool open, typing, picking, russian, uppercase, native, invalid;
    u8 caret_byte;
} LabelView;

static inline void select_game(LabelView *v, const LabelBank *bank) {
    v->slot = bank->slot;
    v->swaps = bank->swaps[v->slot];
    // While off, preview the first slot without enabling it.
    v->game = bank->games[v->slot ? v->slot-1 : 0];
}
static inline const char *action_text(const GameLabels *game, int button, bool ru) {
    if (button==LABEL_L2 && game->active_item) return ru ? "Активка" : "Active item";
    return game->action[button].s;
}
// Restrict stored text to the two alphabets and punctuation in the font atlas.
static inline int caption_length(const Caption *caption) {
    const u8 *p = (const u8 *)caption->s;
    for (int n=0; n<=LABEL_LENGTH; n++) {
        unsigned c=*p++;
        if (!c) return n;
        if (n==LABEL_LENGTH) break;
        if (c>=32 && c<=126) continue;
        if (c!=0xd0 && c!=0xd1) return -1;
        unsigned d=*p++;
        if (c==0xd0 ? (d!=0x81 && (d<0x90 || d>0xbf)) : (d!=0x91 && (d<0x80 || d>0x8f)))
            return -1;
    }
    return -1;
}
static inline void caption_key(int index, bool russian, bool upper, char out[3]) {
    const char *letters = russian ?
        (upper ? "ЙЦУКЕНГШЩЗХФЫВАПРОЛДЖЭЯЧСМИТЬБЮЁЪ" : "йцукенгшщзхфывапролджэячсмитьбюёъ") :
        (upper ? "QWERTYUIOP-ASDFGHJKL:!ZXCVBNM.,/?" : "qwertyuiop-asdfghjkl:!zxcvbnm.,/?");
    if (index >= 33) {
        letters = "1234567890 ";
        index -= 33;
        russian = false;
    }
    int bytes = russian ? 2 : 1;
    memcpy(out,letters+index*bytes,bytes);
    out[bytes]=0;
}
static inline void type_key(LabelView *v) {
    int length=caption_length(&v->draft);
    if (length<0 || length>=LABEL_LENGTH) return;
    char c[3];
    caption_key(v->cursor,v->russian,v->uppercase,c);
    if (!length && c[0]==' ') return;
    strcpy(v->draft.s+strlen(v->draft.s),c);
    if (!length) v->uppercase=false;
}
static inline void erase_key(LabelView *v) {
    size_t i=strlen(v->draft.s);
    if (!i) return;
    do { i--; } while (i && ((u8)v->draft.s[i]&0xc0)==0x80);
    memset(v->draft.s+i,0,sizeof v->draft.s-i);
    if (!i) v->uppercase=true;
}

enum { KEY_X=40, KEY_Y=160, KEY_W=80, KEY_H=68 };
static inline int key_at(int x, int y) {
    x-=KEY_X; y-=KEY_Y;
    if (x<0 || x>=KEY_COLS*KEY_W || y<0 || y>=KEY_ROWS*KEY_H) return -1;
    return y/KEY_H*KEY_COLS+x/KEY_W;
}
