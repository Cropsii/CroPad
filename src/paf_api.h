// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
enum {
#define WIDGET(name,parent,cap) W_##name,
#include "widgets.inc"
#undef WIDGET
    W_COUNT, W_ROW, MAX_ROWS=16
};
enum { PAGE_SETTINGS=1, PAGE_EDITOR, PAGE_ICONS, PAGE_TEXT, PAGE_LINK, PAGE_PLAY, PAGE_DARK, PAGE_COLORS };
#ifdef __cplusplus
extern "C" {
#endif
// Run and request shutdown only on the process main thread.
typedef void (*NativeFrame)(void *);
typedef void (*NativeStage)(const char *name,int code);
int native_run(NativeFrame frame,NativeStage stage);
void native_shutdown(void);
void native_page(int page);
void native_visible(int id, int visible);
void native_text(int id, const char *label);
void native_pressed(int id, int pressed);
void native_mapping(int id, int selected, int held);
void native_progress(int id, int percent);
void native_hinge(int id, float qx, float qw, float y, float z, float opacity);
void native_light(float red,float green,float blue);
void native_glints(int on);
int native_image(int id, int width, int height, const uint32_t *pixels);
void native_row(int index, const char *key, const char *value, int icon_widget);
// A selection of -1 puts the cursor on the Profiles shortcut below the list.
void native_list(int count, int selection);
int native_event(int page);
#ifdef __cplusplus
}
#endif
