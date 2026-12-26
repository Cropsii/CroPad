// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "pad.h"

typedef struct {
    u32 offset;
    int advance, x, y, w, h;
} Glyph;
typedef struct { const Glyph *metrics; const u8 *pixels; } Font;
#include "../assets/font.inc"

static u32 screen[544][960];
#define RGB(c) (0xff000000u | (((c) & 255u) << 16) | ((c) & 0xff00u) | (((c) >> 16) & 255u))
#define BG RGB(0x121417)
#define PANEL RGB(0x1e2125)
#define LINE RGB(0x383c41)
#define EDGE RGB(0x646a71)
#define INK RGB(0xf5f5ef)
#define DIM RGB(0xb2b7bc)
#define GOLD RGB(0xffcc42)
#define WARN RGB(0xff906b)
#define BLACK_INK RGB(0x090b0d)

static void rect(int x, int y, int w, int h, u32 c) {
    if (x < 0 || y < 0 || x + w > 960 || y + h > 544)
        return;
    for (int i = y; i < y + h; i++)
        for (int j = x; j < x + w; j++)
            screen[i][j] = c;
}
static void dot(int x, int y, int r, u32 c) {
    if (x < r || y < r || x + r >= 960 || y + r >= 544)
        return;
    for (int i = -r; i <= r; i++)
        for (int j = -r; j <= r; j++)
            if (i * i + j * j <= r * r)
                screen[y + i][x + j] = c;
}
static void box(int x, int y, int w, int h, int r, u32 c) {
    rect(x+r, y, w-2*r, h, c);
    rect(x, y+r, w, h-2*r, c);
    dot(x+r, y+r, r, c);
    dot(x+w-r-1, y+r, r, c);
    dot(x+r, y+h-r-1, r, c);
    dot(x+w-r-1, y+h-r-1, r, c);
}
static void stroke(int x, int y, int dx, int dy, int radius, u32 col) {
    int w = dx < 0 ? -dx : dx, h = dy < 0 ? -dy : dy;
    int count = w > h ? w : h;
    if (!count) return;
    for (int i = 0; i <= count; i++)
        dot(x+dx*i/count, y+dy*i/count, radius, col);
}
static int glyph(const char **s) {
    unsigned k = (unsigned char)*(*s)++;
    if (k >= 192 && k < 224 && **s)
        k = ((k & 31) << 6) | (*(*s)++ & 63);
    if (k >= 1040 && k <= 1103)
        return 95 + k - 1040;
    if (k == 1025 || k == 1105)
        return k == 1025 ? 159 : 160;
    return k >= 32 && k <= 126 ? k - 32 : 31;
}
static int width(Font font, const char *s) {
    int w = 0;
    while (*s) w += font.metrics[glyph(&s)].advance;
    return w;
}
// Text coordinates use the optical centre of the capital letters as the y axis.
enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
static void text(int x, int y, Font font, int align, u32 c, const char *s) {
    if (align == ALIGN_CENTER) x -= width(font, s) / 2;
    if (align == ALIGN_RIGHT) x -= width(font, s);
    while (*s) {
        const Glyph *g = &font.metrics[glyph(&s)];
        const u8 *pixels = font.pixels + g->offset;
        int u = x + g->x, v = y + g->y;
        x += g->advance;
        if (u < 0 || v < 0 || u + g->w > 960 || v + g->h > 544)
            continue;
        for (int i = 0; i < g->h; i++)
            for (int j = 0; j < g->w; j++) {
                int a = *pixels++;
                if (!a) continue;
                u32 b = screen[v+i][u+j], out = 0xff000000;
                for (int z = 0; z < 24; z += 8)
                    out |= (u32)((((c >> z) & 255)*a + ((b >> z) & 255)*(255-a))/255) << z;
                screen[v+i][u+j] = out;
            }
    }
}
static void mid(int x, int y, const char *s, u32 c) {
    text(x, y, body, ALIGN_CENTER, c, s);
}
static void mark(int x, int y, int unit, u32 c) {
    // A tilted d-pad with a cutout in the centre.
    for (int i = 0; i < unit*7; i++) {
        int start = x + (unit*7-i)/4;
        if (i < unit*2 || i >= unit*5)
            rect(start+unit*2, y+i, 3*unit, 1, c);
        else if (i < unit*3 || i >= unit*4)
            rect(start, y+i, 7*unit, 1, c);
        else {
            rect(start, y+i, 3*unit, 1, c);
            rect(start+4*unit, y+i, 3*unit, 1, c);
        }
    }
}
