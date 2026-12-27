"""Compile-time layout for the Vita PAF plugin. All widget IDs are shared with C."""
from pathlib import Path
import xml.etree.ElementTree as ET

root = ET.Element("resource", version="0.1", type="normal", id="cropad")
page = ET.SubElement(ET.SubElement(root, "pagetable"), "page", id="main")
names = []
parents = {}
caption_width = {}
styles = dict(plane="_common_style_plane_transparent", button="_common_default_style_button",
              text="normal", list_view="_common_style_list_view_transparent",
              progressbar="_common_default_style_progressbar")


def add(parent, kind, name, x=480, y=272, w=960, h=544, style=None):
    names.append(name)
    parents[name] = "W_" + parent.get("id") if parent is not page else "-1"
    widget = ET.SubElement(parent, kind, style=style or styles[kind], id=name)
    layout = dict(pos=f"{x-480}, {272-y}", size=f"{w}, {h}")
    if kind == "text":
        layout["adjust"] = "2, 2"
    ET.SubElement(widget, "layout_hint", layout)
    return widget


def text(parent, name, x, y, style=None, edge=0, limit=0):
    t = add(parent, "text", name, x, y, limit, 32 if limit else 0, style)
    if limit:
        t.find("layout_hint").set("adjust", "0, 0")
    if edge:
        # Keep the text pinned to an edge as the locale or value changes.
        t.find("layout_hint").attrib.update(anchor=f"{edge}, 0")


def button(parent, name, x, y, w, h=46, *, caption=True):
    b = add(parent, "button", name, x, y, w, h)
    if caption:
        # Keep the firmware button and its hit rectangle. The built-in
        # button font is too large for some translations, so use the same
        # native Text child as the list rows, with fixed horizontal insets.
        caption_width[name] = w - 24
        label = ET.SubElement(b, "text", id=name + "_label", style="button_text")
        ET.SubElement(label, "layout_hint", size=f"{w-24}, 32", adjust="0, 0", pos="0, 0")
    return b


def image(parent, name, x, y, w=32, h=32):
    add(parent, "plane", name, x, y, w, h, "surface")


add(page, "plane", "background", style="backdrop")
image(page, "wave", 480, 272, 960, 544)
menu = add(page, "plane", "menu")
image(menu, "facekeys", 78, 32, 112, 32)
text(menu, "heading", 151, 32, "title", 1)
text(menu, "meta", 748, 32, "secondary", 2)
text(menu, "gameMeta", 936, 32, "secondary", 2)
palette = button(menu, "palette", 852, 32, 168, 42)
palette.find("text").set("style", "secondary")
# Both viewport edges are on 32px boundaries. Even the longest list fits.
add(menu, "list_view", "rows", 244, 272, 452, 416)
image(menu, "diagram", 716, 212, 448, 192)
corners = [button(menu, f"map{i}", 652+128*(i%2), 176+72*(i//2), 118, 62)
           for i in range(4)]
button(menu, "map4", 564, 87, 116, 42)
button(menu, "map5", 868, 87, 116, 42)
text(menu, "hint", 716, 341, limit=444)
text(menu, "detail", 716, 375, "secondary", limit=444)
button(menu, "extra", 610, 433, 192)
button(menu, "aux", 822, 433, 192)
button(menu, "footer0", 128, 508, 218)
button(menu, "footer1", 362, 508, 218)
button(menu, "footer2", 824, 508, 234)
text(menu, "confirm", 550, 508, "secondary", limit=140)
text(menu, "start", 662, 508, "secondary")
# Keep the map button IDs contiguous. Place each symbol beside the label,
# with the longer shoulder names using the space between the two buttons.
for i, corner in enumerate(corners):
    image(corner, f"mapIcon{i}", 446, 272)
image(menu, "mapIcon4", 646, 87)
image(menu, "mapIcon5", 786, 87)

# Leave the middle of the screen open for the live preview.
colors = add(page, "plane", "colors")
text(colors, "colorTitle", 24, 35, "title", 1)
text(colors, "colorName", 936, 35, "title", 2)
for i in range(12):
    b = button(colors, f"swatch{i}", 105+150*(i%6), 348+70*(i//6), 140, 58, caption=False)
    image(b, f"sample{i}", 480, 272, 96, 32)
    text(b, f"mark{i}", 423, 272, "normal")
button(colors, "dismiss", 144, 508, 228)
button(colors, "motion", 480, 508, 380)
button(colors, "apply", 816, 508, 228)

icons = add(page, "plane", "picker")
text(icons, "group", 480, 40, "title")
for i in range(24):
    b = button(icons, f"cell{i}", 135+138*(i%6), 114+86*(i//6), 112, 68, caption=False)
    image(b, f"art{i}", 480, 272)
text(icons, "caption", 480, 442)
for i in range(4):
    button(icons, f"pick{i}", 129+234*i, 508, 202)

ime = add(page, "plane", "ime")
text(ime, "prompt", 480, 42)
text(ime, "draft", 480, 105)
text(ime, "warning", 480, 155)
status = add(page, "plane", "status")
for i, y in enumerate((62, 177, 235, 308, 432)):
    text(status, f"message{i}", 480, y, "title" if i == 1 else "normal", limit=910)
add(status, "progressbar", "progress", 480, 365, 560, 30)
button(status, "back", 143, 508, 246)
button(status, "search", 817, 508, 246)

game = add(page, "plane", "game")
for i in range(4):
    x, y = 162+636*(i%2), 99+346*(i//2)
    button(game, f"zone{i}", x, y, 300, 174, caption=False)
    text(game, f"key{i}", x, y-42, "title")
    image(game, f"symbol{i}", x, y)
    text(game, f"action{i}", x, y+43, limit=276)
for i, stick_x in enumerate((92, 868)):
    # Keep the physical shoulder's icon above the stick. The button name
    # occupies the same spot when the profile has no icon for this action.
    inward = 1 if i == 0 else -1
    text(game, f"shoulder{i}", stick_x-48*inward, 212, "compact", limit=56)
    image(game, f"badge{i}", stick_x, 212)
    text(game, f"plain{i}", stick_x, 212, "compact", limit=48)
    text(game, f"ability{i}", stick_x+122*inward, 212, f"ability_text{i}", limit=196)
for i, y in enumerate((35, 83, 132, 379)):
    text(game, f"stat{i}", 480, y, limit=300)
image(game, "sticks", 480, 293, 960, 120)
button(game, "touchpad", 480, 269, 308, 148)
text(game, "sensor", 480, 302)
image(game, "fingers", 480, 269, 304, 148)
button(game, "ps", 396, 446, 136, 42)
button(game, "click", 564, 446, 136, 42)
button(game, "blank", 480, 503, 288, 53)
text(game, "shortcut", 480, 441)
text(game, "exit", 480, 494)
add(page, "progressbar", "hold", 480, 530, 920, 24)

# Append after the interactive IDs to preserve the contiguous picker grids.
# A single shared highlight sits inside the upper lip of each PAF button.
glints = []
for group in (menu, colors, icons):
    for b in group.findall("button"):
        w, h = map(int, b.find("layout_hint").get("size").split(","))
        name = "glint_" + b.get("id")
        glints.append(name)
        image(b, name, 480, 272 - h//2 + 8, w - 24, 10)
assert glints[0] == "glint_palette" and glints[-1] == "glint_pick3"

templates = ET.SubElement(root, "templatetable")
for row_id, height in (("row", 41), ("action_row", 56)):
    template = ET.SubElement(templates, "template", fast_open="1", id=row_id)
    item = ET.SubElement(template, "list_item", style="_common_style_list_item_transparent", id="item")
    ET.SubElement(item, "layout_hint", adjust="0, 2", size=f"452, {height}")
    entry = ET.SubElement(item, "button", style="list_entry", id="entry")
    ET.SubElement(entry, "layout_hint", size=f"452, {height}")
    # Separate native labels keep both columns aligned without measuring spaces.
    right = -18
    if row_id == "action_row":
        icon = ET.SubElement(entry, "plane", style="surface", id="action_icon")
        ET.SubElement(icon, "layout_hint", size="32, 32", pos="194, 0")
        right = -60
    for field, edge, inset in (("cursor", 1, 8), ("key", 1, 32), ("value", 2, right)):
        t = ET.SubElement(entry, "text", style="normal", id=field)
        ET.SubElement(t, "layout_hint", align=f"{edge}, 0", anchor=f"{edge}, 0",
                      adjust="2, 2", size="0, 0", pos=f"{inset}, 0")

table = ET.SubElement(root, "styletable")
for key, color in (("backdrop", "0.063, 0.078, 0.106, 1"),
                   ("surface", "1, 1, 1, 1")):
    plane = ET.SubElement(table, "style_plane", color=color, planeobj="fill", id=key)
    ET.SubElement(plane, "planeobj", id="fill")
for name, size, color in (("normal", 18, "1, 1, 1, 1"), ("title", 22, "1, 1, 1, 1"),
                          ("button_text", 18, "1, 1, 1, 1"), ("compact", 16, "1, 1, 1, 1"),
                          ("secondary", 16, "0.76, 0.81, 0.88, 1")):
    style = ET.SubElement(table, "style_text", textobj="glyphs", id=name)
    ET.SubElement(style, "textobj", font_size=str(size), color=color,
                  align_x="1", align_y="1", word_wrap="0", ellipsis="1", id="glyphs")
for i, align in enumerate(("0", "2")):
    style = ET.SubElement(table, "style_text", textobj="glyphs", id=f"ability_text{i}")
    ET.SubElement(style, "textobj", font_size="16", color="0.76, 0.81, 0.88, 1",
                  align_x=align, align_y="1", word_wrap="0", ellipsis="1", id="glyphs")
# The list textures and pressed state come from the firmware's common resource.
row = ET.SubElement(table, "style_button", bg_obj="bg", glow_obj="glow", label_obj="label", id="list_entry")
ET.SubElement(row, "planeobj", texture0="_common_texture_list_70px", id="bg")
ET.SubElement(row, "planeobj", texture0="_common_texture_list_glow_70px", id="glow")
ET.SubElement(row, "textobj", font_size="18", color="1, 1, 1, 1", word_wrap="0",
              align_x="1", align_y="1", ellipsis="0", emboss="0", id="label")
for table in ("stringtable", "texturetable", "filetable"):
    ET.SubElement(root, table)
assert len(names) == len(set(names))
ET.indent(root)
ET.ElementTree(root).write("build/cropad.xml", encoding="utf-8", xml_declaration=True)
Path("build/widgets.inc").write_text("".join(f"WIDGET({name}, {parents[name]}, {caption_width.get(name, 0)})\n" for name in names))
