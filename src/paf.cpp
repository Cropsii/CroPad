// SPDX-License-Identifier: GPL-3.0-or-later
// Only the display owner calls PAF. The input thread consumes one tagged event.
#include <psp2/sysmodule.h>
#include <limits>
#include <paf.h>
#include "paf_api.h"

using namespace paf;
using namespace paf::ui;

static Framework *framework;
static Plugin *plugin;
static Widget *widgets[W_COUNT];
static const char *const names[]={
#define WIDGET(name,parent,cap) #name,
#include "widgets.inc"
#undef WIDGET
};
static const int parents[]={
#define WIDGET(name,parent,cap) parent,
#include "widgets.inc"
#undef WIDGET
};
static const char *const caption_names[]={
#define WIDGET(name,parent,cap) cap ? #name "_label" : nullptr,
#include "widgets.inc"
#undef WIDGET
};
static Widget *text_targets[W_COUNT];
static ListView *row_list;
static int page, pending, selected=-1, row_count;
static char labels[W_COUNT][256];
struct Row {char key[64],value[96]; int icon;};
static graph::Surface *surfaces[W_COUNT];
static Row rows[MAX_ROWS];
static bool visible[W_COUNT], pressed[W_COUNT], wave_ready;
static bool folding;

static void decide(int32_t, Handler *, Event *, void *data) {
    if (folding) return; // A moving target must not activate a different row.
    int id=(int)(uintptr_t)data;
    __atomic_store_n(&pending,(page<<16)|id,__ATOMIC_RELEASE);
}
int native_event(int current) {
    int event=__atomic_exchange_n(&pending,0,__ATOMIC_ACQUIRE);
    return event && (event>>16)==current ? event&65535 : -1;
}

// sceCtrl owns navigation. Removing EV_FOCUS from the event mask alone
// leaves the widget registered in the PAF focus tree on a held D-pad.
static void touch_only(Widget *w) {
    if (w->IsFocusEnable()) w->EnableFocusEvent(false);
    w->DisableEvent(EV_KEYCODE | EV_ANALOG | EV_FOCUS);
}

static void bind_button(Widget *button,int id) {
    button->SetEventCallback(ButtonBase::CB_BTN_DECIDE,decide,(void *)(uintptr_t)id);
}
static void label(Widget *w,const char *s) {
    w->SetString(paf::common::string_util::ToWString(paf::string(s)));
}
static void update_item(ListItem *item,int i) {
    if (!item || i<0 || i>=MAX_ROWS) return;
    Widget *button=item->FindChild("entry");
    if (!button) return;
    Widget *key=button->FindChild("key");
    Widget *value=button->FindChild("value");
    Widget *cursor=button->FindChild("cursor");
    if (!key || !value || !cursor) return;
    bool active=i==selected;
    label(key,rows[i].key);
    label(value,rows[i].value);
    label(cursor,active ? ">" : "");
    // Recycled cells must lose the previous slot's icon, even when the
    // caption stays the same. Share the diagram's texture with the row.
    if (page==PAGE_EDITOR) {
        Widget *icon=button->FindChild("action_icon");
        int id=rows[i].icon;
        if (icon) {
            if (id>=W_mapIcon0 && id<=W_mapIcon5 && visible[id] && surfaces[id] &&
                icon->SetTexture(intrusive_ptr<graph::Surface>(surfaces[id],true))>=0)
                icon->Show();
            else icon->Hide();
        }
    }
    cursor->SetColor(0.44f,0.80f,1.0f,1.0f);
    if (active) {
        key->SetColor(0.44f,0.80f,1.0f,1.0f);
        value->SetColor(0.60f,0.88f,1.0f,1.0f);
    } else {
        key->SetColor(1.0f,1.0f,1.0f,1.0f);
        value->SetColor(0.76f,0.81f,0.88f,1.0f);
    }
}

class Rows final : public listview::ItemFactory {
public:
    ListItem *Create(CreateParam &p) override {
        Plugin::TemplateOpenParam param;
        if (plugin->TemplateOpen(p.parent,page==PAGE_EDITOR ? "action_row" : "row",param)!=0) return nullptr;
        auto item=static_cast<ListItem *>(p.parent->GetChild(p.parent->GetChildrenNum()-1));
        if (!item) return nullptr;
        touch_only(item);
        return item;
    }
    void Start(StartParam &p) override {
        // A cell may be reused after a profile change.
        Widget *button=p.list_item->FindChild("entry");
        if (button) {
            touch_only(button);
            bind_button(button,W_ROW+p.cell_index);
        }
        update_item(p.list_item,p.cell_index);
        p.list_item->Show();
    }
    void Stop(StopParam &p) override { p.list_item->Hide(); }
};

void native_row(int i,const char *key,const char *value,int icon) {
    if (i<0 || i>=MAX_ROWS) return;
    Row &r=rows[i];
    if (r.icon==icon && !sce_paf_strcmp(r.key,key) && !sce_paf_strcmp(r.value,value)) return;
    r.icon=icon;
    sce_paf_snprintf(r.key,sizeof r.key,"%s",key);
    sce_paf_snprintf(r.value,sizeof r.value,"%s",value);
    if (i<row_count) update_item(row_list->GetListItem(0,i),i);
}
void native_list(int n,int focus) {
    if (n<1 || n>MAX_ROWS || focus< -1 || focus>=n) return;
    int prev=selected;
    selected=focus;
    // The full list fits the viewport. Changing the selection must never
    // displace the rows under the user's finger or trigger PAF auto-scroll.
    if (row_count!=n) {
        if (row_count) row_list->DeleteCell(0,0,row_count);
        row_count=n;
        float height=page==PAGE_EDITOR ? 56.0f : 41.0f;
        row_list->SetCellSizeDefault(0,{452.0f,height,0.0f,0.0f});
        row_list->InsertCell(0,0,n);
    } else if (prev!=focus) {
        if (prev>=0) update_item(row_list->GetListItem(0,prev),prev);
        if (focus>=0) update_item(row_list->GetListItem(0,focus),focus);
    }
}
void native_visible(int id,int on) {
    if (visible[id]==!!on) return;
    visible[id]=!!on;
    if (on) widgets[id]->Show();
    else widgets[id]->Hide();
}
void native_page(int p) {
    if (page==p) return;
    __atomic_store_n(&pending,0,__ATOMIC_RELEASE);
    // A black overlay in the scene can obscure the very first frame. Only
    // blank the background when the game explicitly requests a dark screen.
    if (p==PAGE_DARK) {
        native_visible(W_hold,0);
        widgets[W_background]->SetColor(0,0,0,1);
    } else if (page==PAGE_DARK) {
        widgets[W_background]->SetColor(0.063f,0.078f,0.106f,1);
    }
    page=p;
    native_visible(W_wave,wave_ready && p!=PAGE_DARK && p!=PAGE_PLAY && p!=PAGE_TEXT);
    native_visible(W_colors,p==PAGE_COLORS);
    native_visible(W_menu,p==PAGE_SETTINGS || p==PAGE_EDITOR);
    native_visible(W_picker,p==PAGE_ICONS);
    native_visible(W_ime,p==PAGE_TEXT);
    native_visible(W_status,p==PAGE_LINK);
    native_visible(W_game,p==PAGE_PLAY);
}
void native_text(int id,const char *s) {
    native_visible(id,s!=nullptr);
    if (!s || !sce_paf_strcmp(labels[id],s)) return;
    sce_paf_snprintf(labels[id],sizeof labels[id],"%s",s);
    label(text_targets[id],s);
}
void native_pressed(int id,int on) {
    if (pressed[id]==!!on) return;
    pressed[id]=!!on;
    static_cast<ButtonBase *>(widgets[id])->ChangeButtonState(
        on ? ButtonBase::ST_BTN_PRESS : ButtonBase::ST_BTN_NORMAL);
}
void native_mapping(int id,int focused,int held) {
    static bool highlighted[6];
    // Highlight actual presses without generating simulated button events.
    static bool physical[6];
    int slot=id-W_map0;
    if (highlighted[slot]==!!focused && physical[slot]==!!held) return;
    highlighted[slot]=!!focused;
    physical[slot]=!!held;
    if (held) widgets[id]->SetColor(0.35f,0.64f,1.0f,1.0f);
    else if (focused) widgets[id]->SetColor(0.44f,0.80f,1.0f,1.0f);
    else widgets[id]->SetColor(1.0f,1.0f,1.0f,1.0f);
}
void native_progress(int id,int percent) {
    native_visible(id,percent>=0);
    if (percent>=0) static_cast<ProgressBar *>(widgets[id])->SetValue(percent>100 ? 100 : percent);
}
void native_hinge(int id,float qx,float qw,float y,float z,float opacity) {
    // The VitaSDK PAF adapter wraps a single SceFQuaternion with no public
    // component constructor. Copy the native xyzw layout without type punning.
    SceFQuaternion raw={qx,0,0,qw};
    alignas(16) math::quaternion rotation;
    static_assert(sizeof rotation==sizeof raw,"PAF quaternion layout");
    sce_paf_memcpy(&rotation,&raw,sizeof raw);
    auto panel=widgets[id];
    panel->SetQuat(rotation);
    panel->SetPos(0.0f,y,z);
    panel->SetMetaAlpha(opacity);
    folding=qx>0.08f || qx< -0.08f;
}
void native_light(float red,float green,float blue) {
    widgets[W_rim]->SetColor(red,green,blue,1.0f);
}
void native_glints(int on) {
    graph::Surface *source=surfaces[W_glint_palette];
    for (int id=W_glint_palette;id<=W_glint_pick3;id++) {
        if (on && source && !surfaces[id] &&
            widgets[id]->SetTexture(intrusive_ptr<graph::Surface>(source,true))>=0)
            surfaces[id]=source;
        native_visible(id,on && surfaces[id]);
    }
}
int native_image(int id,int width,int height,const uint32_t *pixels) {
    // The plane owns its surface. A width multiple of 16 keeps rows aligned.
    native_visible(id,pixels!=nullptr);
    if (!pixels) return 1;
    if (!surfaces[id]) {
        intrusive_ptr<graph::Surface> tex(new graph::Surface(gutil::GetDefaultSurfacePool(),
            width,height,ImageMode_RGBA8888,ImageOrder_Linear,1,64,width*4,1,false),true);
        if (!tex.get() || widgets[id]->SetTexture(tex)<0) { native_visible(id,0); return 0; }
        surfaces[id]=tex.get();
    }
    graph::Surface *s=surfaces[id];
    void *base=s->Lock();
    if (!base) { native_visible(id,0); return 0; }
    for (int i=0;i<height;++i)
        sce_paf_memcpy((uint8_t*)base+i*width*4,pixels+i*960,width*4);
    s->Unlock();
    if (id==W_wave) wave_ready=true;
    return 1;
}

static void loaded(Plugin *p) {
    Plugin::PageOpenParam po;
    po.option=Plugin::PageOption_None;
    auto scene=p->PageOpen("main",po);
    if (!scene) return;
    touch_only(scene);
    for (int id=0;id<W_COUNT;++id) {
        Widget *parent=parents[id]<0 ? scene : widgets[parents[id]];
        widgets[id]=parent->FindChild(names[id]);
        if (!widgets[id]) return;
        touch_only(widgets[id]);
        text_targets[id]=widgets[id];
        if (caption_names[id]) {
            Widget *caption=widgets[id]->FindChild(caption_names[id]);
            if (caption) {
                touch_only(caption);
                text_targets[id]=caption;
            }
        }
        visible[id]=true;
    }
    native_visible(W_wave,0);
    native_visible(W_rim,0);
    widgets[W_rim]->DisableEvent(EV_TOUCH | EV_POINT);
    for (int id=W_glint_palette;id<=W_glint_pick3;id++)
        widgets[id]->DisableEvent(EV_TOUCH | EV_POINT);
    native_glints(0);
    plugin=p;
    row_list=static_cast<ListView *>(widgets[W_rows]);
    row_list->SetItemFactory(new Rows);
    row_list->InsertSegment(0,1);
    row_list->SetSegmentLayoutType(0,ListView::LAYOUT_TYPE_LIST);
    for (int i=W_map0;i<=W_footer2;i++) bind_button(widgets[i],i);
    for (int i=W_cell0;i<=W_cell23;i+=2) bind_button(widgets[i],i);
    for (int i=W_pick0;i<=W_pick3;i++) bind_button(widgets[i],i);
    for (int i=W_swatch0;i<=W_swatch11;i+=3) bind_button(widgets[i],i);
    for (int i : {W_palette,W_dismiss,W_motion,W_apply}) bind_button(widgets[i],i);
    bind_button(widgets[W_back],W_back);
    bind_button(widgets[W_search],W_search);
    for (int id : {W_hold,W_progress}) {
        auto bar=static_cast<ProgressBar *>(widgets[id]);
        bar->SetMinValue(0);
        bar->SetMaxValue(100);
    }

}

void native_shutdown(void) {
    framework->RequestShutdown();
}

int native_run(NativeFrame frame,NativeStage stage) {
    // This is a weak import. Do not construct even a PAF string before loading.
    uint32_t args[]={0x1000000,0xea60,0x40000,0,0,0};
    int result=-1;
    SceSysmoduleOpt opt={};
    opt.result=&result;
    stage("PAF_LOAD",0);
    int rc=sceSysmoduleLoadModuleInternalWithArg(SCE_SYSMODULE_INTERNAL_PAF,
            sizeof args,args,&opt);
    if (rc!=0 || result!=0) return rc!=0 ? rc : result;
    stage("PAF_FRAMEWORK",0);
    Framework::InitParam params;
    params.mode=Framework::Mode_Normal;
    params.allow_button_control=false;
    framework=new Framework(params);
    if (!framework) return -1;
    stage("PAF_RESOURCES",0);
    framework->LoadCommonResourceSync();
    Plugin::InitParam init;
    init.name="cropad";
    init.caller_name="__main__";
    init.resource_file="app0:/cropad.rco";
    init.start_func=loaded;
    stage("PAF_PLUGIN",0);
    Plugin::LoadSync(init);
    if (!row_list) return -2;
    // Run owns both display submission and input dispatch. Update by itself
    // is not the application loop used by the VitaSDK PAF examples.
    paf::common::MainThreadCallList::Register(frame,nullptr);
    stage("PAF_RUN",0);
    return framework->Run();
}
