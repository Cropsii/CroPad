"""Single version source, shared by the app, packaging and CI."""
import re
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
version = re.search(r'^#define CROPAD_VERSION "([0-9]+\.[0-9]\.[0-9])"$',
                    (root / "src/version.h").read_text(), re.M)
if not version:
    raise SystemExit("Expected major.minor.patch in src/version.h (minor and patch 0-9)")
VERSION = version.group(1)
major, minor, patch = (int(x) for x in VERSION.split("."))
if major > 99 or VERSION != f"{major}.{minor}.{patch}":
    raise SystemExit("Version must fit Vita APP_VER")
SFO_VERSION = f"{major:02}.{minor}{patch}"

if __name__ == "__main__":
    if len(sys.argv) != 2 or sys.argv[1] not in ("version", "sfo"):
        raise SystemExit("usage: version.py version|sfo")
    print(VERSION if sys.argv[1] == "version" else SFO_VERSION)
