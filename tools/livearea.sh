#!/bin/sh
# Regenerate Vita shell artwork and documentation from the framebuffer renderer.
set -eu
mkdir -p build
"${HOST_CC:-cc}" -std=c11 -O2 -Isrc tests/preview.c -o build/preview
python3 - <<'PY'
from pathlib import Path
from subprocess import check_output
from PIL import Image

def render(mode, lang="en"):
    data = check_output(["build/preview", mode, lang])
    return Image.frombytes("RGBA", (960, 544), data).convert("RGB")

area = Path("assets/livearea/contents")
for mode, size, path in [
    ("icon", (128, 128), "assets/icon0.png"),
    ("background", (840, 500), area / "bg.png"),
    ("gate", (280, 158), area / "startup.png"),
]:
    picture = render(mode).crop((0, 0, *size)).quantize(256)
    # The Vita shell requires an 8-bit palette even for a two-colour icon.
    picture.putpalette(bytes(picture.getpalette()).ljust(768, b"\0"))
    picture.save(path, bits=8)
    assert Path(path).read_bytes()[24:29] == bytes([8, 3, 0, 0, 0]), path

for mode in ("known", "game", "ds4", "reconnect", "ds4menu", "isaac", "labels", "triggers", "icons", "library"):
    render(mode).save(f"docs/images/{mode}.png")
    render(mode, "ru").save(f"docs/images/{mode}-ru.png")
PY
