"""CroPad release checks. No external dependencies. Run from the project root."""
from pathlib import Path
from struct import unpack_from
import re
import sys
import subprocess
import xml.etree.ElementTree as ET
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from version import VERSION, SFO_VERSION


def require(cond, detail):
    if not cond:
        raise SystemExit("VPK check failed: " + detail)


def fields(blob):
    require(blob[:4] == b"\0PSF", "SFO header")
    keys, values, n = unpack_from("<III", blob, 8)
    result = {}
    for idx in range(n):
        pos, kind, length, limit, offset = unpack_from("<HHIII", blob, 20 + 16 * idx)
        name = blob[keys + pos:].split(b'\0', 1)[0].decode("ascii")
        require(length <= limit and values + offset + length <= len(blob), name)
        if kind == 0x204:
            data = blob[values + offset:values + offset + length]
            require(data.endswith(b'\0'), name)
            result[name] = data[:-1]
    return result


with zipfile.ZipFile(sys.argv[1]) as pkg:
    require(pkg.testzip() is None, "file CRC")
    require(len(pkg.namelist()) == len(set(pkg.namelist())), "duplicate paths")
    data = fields(pkg.read("sce_sys/param.sfo"))
    app = data["TITLE_ID"]
    require(data["STITLE"] == b"CroPad" and data["TITLE"] == b"CroPad - Bluetooth Gamepad for PC", "Vita titles")
    require(re.fullmatch(rb"[A-Z]{4}[0-9]{5}", app), repr(app))
    require(data["CONTENT_ID"].split(b"-")[1] == app + b"_00", "CONTENT_ID")
    require(data["APP_VER"] == SFO_VERSION.encode() and data["CATEGORY"] == b"gd", "version or category")
    print("OK SFO", app.decode(), data["APP_VER"].decode(), data["CONTENT_ID"].decode())
    for name in ("eboot.bin", "cropadbt141.skprx", "live.self", "native.self", "live-paf.self"):
        b = pkg.read(name)
        require(b[:4] == b"SCE\0" and b == Path('build', name).read_bytes(), name)
    require(b"ux0:app/" + app + b"/cropadbt141.skprx\0" in Path("build/launch.elf").read_bytes(),
            "driver location in launcher")
    require(app + b"\0" in Path("build/bt.elf").read_bytes(), "driver process identity")
    rco = pkg.read("cropad.rco")
    require(rco[:4] == b"RCOF" and rco == Path("build/cropad.rco").read_bytes(), "PAF plugin")
    layout = ET.parse("build/cropad.xml")
    viewport=layout.find(".//list_view[@id='rows']/layout_hint")
    _, height = map(int,viewport.get("size").split(","))
    for template, count in (("row",10), ("action_row",7)):
        item=layout.find(f".//template[@id='{template}']/list_item")
        cell=item.find("layout_hint").get("size")
        require(item.find("button/layout_hint").get("size")==cell, template+" touch area")
        require(int(cell.split(",")[1])*count<=height, template+" fits viewport")
        require({t.get("id") for t in item.findall("button/text")}=={"key","value","cursor"},
                template+" columns and cursor")
    require(all(layout.find(f".//button[@id='map{i}']") is not None for i in range(6)),
            "hardware map buttons")
    require(all(layout.find(f".//plane[@id='mapIcon{i}']") is not None for i in range(6))
            and layout.find(".//template[@id='action_row']//plane[@id='action_icon']") is not None,
            "profile icons on diagram and in action rows")
    palette = layout.find(".//button[@id='palette']/layout_hint")
    x,y = map(int,palette.get("pos").split(","))
    w,h = map(int,palette.get("size").split(","))
    meta = int(layout.find(".//text[@id='meta']/layout_hint").get("pos").split(",")[0])
    require(x+w//2==456 and x-w//2>=meta+16 and 0<=272-y-h//2 and 272-y+h//2<64,
            "palette aligned top right, clear of battery and shoulders")
    for style in ("_common_default_style_button", "_common_texture_list_70px",
                  "_common_texture_list_glow_70px", "button_text"):
        require(layout.find(f".//*[@style='{style}']") is not None or
                layout.find(f".//*[@texture0='{style}']") is not None, style)
    require(len(layout.findall(".//button[@style='_common_default_style_button']")) >= 24,
            "firmware button styles")
    for panel in ("menu", "colors", "picker"):
        for b in layout.findall(f".//plane[@id='{panel}']/button"):
            glint=b.find("plane[@id='glint_"+b.get("id")+"']/layout_hint")
            require(glint is not None, "missing button glint")
            w,h=map(int,b.find("layout_hint").get("size").split(","))
            gw,gh=map(int,glint.get("size").split(","))
            x,y=map(int,glint.get("pos").split(","))
            require(2*abs(x)+gw<w and 2*abs(y)+gh<h,"glint outside button")
    game=layout.find(".//plane[@id='game']")
    require(game.find(".//*[@id='rim']") is None, "no DS4 screen glow")

    def game_box(name):
        hint=game.find(f"./*[@id='{name}']/layout_hint")
        x,y=map(int,hint.get("pos").split(","))
        w,h=map(int,hint.get("size").split(","))
        return 480+x-w//2,272-y-h//2,480+x+w//2,272-y+h//2

    for side,stick in enumerate((92,868)):
        zone=game_box(f"zone{side}")
        badge=game_box(f"badge{side}")
        plain=game_box(f"plain{side}")
        label=game_box(f"shoulder{side}")
        action=game_box(f"ability{side}")
        require(badge[0]+badge[2]==plain[0]+plain[2]==2*stick,"badge above its stick")
        for box in (badge,plain,label,action):
            require(zone[0]<=box[0]<box[2]<=zone[2] and
                    zone[3]<box[1]<box[3]<game_box("sticks")[1],"shoulder in its lane")
        for boxes in ((badge,label,action),(plain,action)):
            ordered=sorted(boxes)
            require(all(a[2]<=b[0] for a,b in zip(ordered,ordered[1:])), "separate shoulder labels")
    caption_style=layout.find(".//style_text[@id='button_text']/textobj")
    require(int(caption_style.get("font_size"))<=18 and caption_style.get("word_wrap")=="0"
            and caption_style.get("ellipsis")=="1", "native button font and overflow")
    for button in layout.findall(".//page//button"):
        name=button.get("id")
        if name.startswith(("zone","cell","swatch")):
            continue
        label=button.find(f"text[@id='{name}_label']/layout_hint")
        require(label is not None and label.get("adjust")=="0, 0",name+" fixed caption")
        w,h=map(int,button.find("layout_hint").get("size").split(","))
        tw,th=map(int,label.get("size").split(","))
        require(0<tw<=w-24 and 18<=th<=h-8,name+" caption insets")
    print("OK all 5 payloads, PAF plugin, launcher path and driver ID")
    prefix = "sce_sys/livearea/contents/"
    xml = ET.fromstring(pkg.read(prefix + "template.xml"))
    require(xml.findtext("livearea-background/image") == "bg.png", "LiveArea background")
    require(xml.findtext("gate/startup-image") == "startup.png", "LiveArea gate")
    sizes = {"sce_sys/icon0.png": (128, 128), prefix + "bg.png": (840, 500),
             prefix + "startup.png": (280, 158)}
    for name, dims in sizes.items():
        b = pkg.read(name)
        require(b[:8] == b"\x89PNG\r\n\x1a\n" and b[12:16] == b"IHDR", name)
        require(unpack_from(">IIBBBBB", b, 16) == (*dims, 8, 3, 0, 0, 0), name + " IHDR")
        require(b"PLTE" in b and b"IDAT" in b and b"IEND" in b, name + " chunks")
        print("OK indexed 8-bit, non-interlaced", name, dims)

dis = subprocess.check_output(["arm-vita-eabi-objdump","-d","build/bt.elf"],text=True)
require(not re.search(r"\s+v(ld|st|mov|push|pop|dup|orr|add|sub)",dis),"vector instruction in kernel build")
startup = dis.split("<module_start>:",1)[1].split("\n\n",1)[0]
for forbidden in ("ksceBt","taiHook","taiGetModule","<reset>","ksceKernelSysrootGetSystemSwVersion","<init_bt>","ksceIo"):
    require(forbidden not in startup,"unexpected eager initialization")
require(b"CroPad-024-running" in Path("build/launch.elf").read_bytes(),"launch check")
require(b"CroPad-024-running" in Path("build/live.elf").read_bytes(),"stop cleanup")
require(b"cro141Call" in Path("build/imports.yml").read_bytes(),"new bridge ABI")
for name in ("launch", "live", "native", "live-paf"):
    program = Path("build", name + ".elf").read_bytes()
    require(b"CPD7" in program, name + " wave settings format")
    require(f"CroPad-{VERSION}.log".encode() in program and b"LOG_SYNC" in program, name + " logging")
    symbols = subprocess.check_output(["arm-vita-eabi-nm", "build/" + name + ".elf"], text=True)
    if name in ("native", "live-paf"):
        require(all(symbol not in symbols for symbol in
                    ("native_hinge", "Widget7SetQuat", "Widget6SetPos", "Widget12SetMetaAlpha")),
                name+" unsafe panel transforms")
        require(b"app0:/cropad.rco" in program and all(api in symbols for api in
                ("sceSysmoduleLoadModuleInternalWithArg", "Framework3Run", "ListView10InsertCell",
                 "MainThreadCallList", "sceDisplayGetFrameBuf", "Plugin8PageOpen", "Plugin12TemplateOpen",
                 "sceImeOpen","sceImeUpdate","sceImeClose",
                 "sceMotionStartSampling","sceMotionGetSensorState","sceMotionStopSampling")), name+" native UI")
    else:
        require("sceImeOpen" not in symbols and "sce_paf_" not in symbols and "Framework3Run" not in symbols,
                name+" Classic must boot independently")
    require(not re.search(r"\bsceBt\w+", symbols), name + " eager SceBt import")
    require(("cro141Call" in symbols) == (name in ("live","live-paf")), name + " bridge dependency")
require(b"app0:live.self" in Path("build/launch.elf").read_bytes(), "live SELF location")
print("OK integer-only kernel build, deferred Bluetooth, synced log paths and safe launcher imports")

symbols = subprocess.check_output(["arm-vita-eabi-nm","build/bt.elf"],text=True)
require("GetRegisteredInfo" not in symbols and "cached_devices" not in symbols,"unexpected enumeration")
require("ksceBtReadEvent" in symbols, "event import")
require(b"BT_EVENTS_ONLY" in Path("build/live.elf").read_bytes(),"event stage")
print("OK event-only driver, no registered-device imports")
live_symbols=subprocess.check_output(["arm-vita-eabi-nm","build/live.elf"],text=True)
require("scePowerRequestDisplayOff" not in live_symbols and "scePowerRequestDisplayOn" not in live_symbols,
        "display power changes can disable input")
for symbol in ("sceTouchPeek", "sceKernelCreateThread", "sceKernelWaitThreadEnd"):
    require(symbol in subprocess.check_output(["arm-vita-eabi-nm","build/live.elf"],text=True),symbol)
require(b"CroPad.cfg" in Path("build/launch.elf").read_bytes() and
        b"CroPad.cfg" in Path("build/live.elf").read_bytes(),"saved settings")
for app in ("launch", "live"):
    require(b"CroPad.labels" in Path("build", app+".elf").read_bytes(), app+" game labels")
print("OK display controls, labels and settings in release payloads")
bt_calls=set(re.findall(r"\bksceBt\w+",symbols))
require(bt_calls=={"ksceBtGetConfiguration","ksceBtReadEvent","ksceBtRegisterCallback",
    "ksceBtSetInquiryScan","ksceBtUnregisterCallback","ksceBtStartConnect","ksceBtStartDisconnect"},"unexpected Bluetooth imports")
require(b"cro27Call" not in Path("build/live.elf").read_bytes(),"old kernel bridge")
print("OK only approved Bluetooth imports including StartConnect/StartDisconnect, versioned reconnect interface")

for metric in (b"INPUT_HZ", b"HID_HZ", b"INPUT_GAP_US", b"DISPLAY_THREAD", b"DS4_PROFILE", b"DS4_EXTENDED"):
    require(metric in Path("build/live.elf").read_bytes(),"rate control and renderer")
print("OK live app thread and sampling metrics")

require("ds4_make_input" in symbols and "ds4_handle_control" in symbols, "DS4 report handlers")
require(b"Wireless Controller" in Path("build/bt.elf").read_bytes(), "DS4 SDP name")
require("sceMotionGetSensorState" in subprocess.check_output(["arm-vita-eabi-nm","build/live.elf"],text=True),"motion sampler")
print("OK DS4 reports, SDP and motion imports")

for elf in ("launch","live"):
    require(b"CroPad.host" in Path("build",elf+".elf").read_bytes(),"saved host file")
for metric in (b"PC_SAVED",b"USE_SAVED_PC",b"RETURN_RESULT"):
    require(metric in Path("build/live.elf").read_bytes(),"saved host diagnostics")
require("request_hid" in symbols,"outbound HID channels")
print("OK paired-host storage and active L2CAP requests")
require(all(x in Path("build/live.elf").read_bytes() for x in (b"TX_PRESSURE", b"CHANNEL_RETRIES")), "recovery counters")
