"""Normalize vita-pack-vpk output to a standard non-ZIP64 VPK.
Uses the same ZIP packaging as the owner-tested 1.4.1 repack.
The SELF, SFO and all other payload bytes are unchanged.
"""
from pathlib import Path
import sys
from zipfile import ZipFile, ZIP_DEFLATED

source = Path(sys.argv[1])
temp = source.with_suffix(".tmp")
try:
    with ZipFile(source) as original, ZipFile(temp, "w", ZIP_DEFLATED, allowZip64=False) as out:
        for name in original.namelist():
            out.writestr(name, original.read(name))
    with ZipFile(temp) as normalized:
        if normalized.testzip() is not None:
            raise ValueError("Invalid VPK CRC")
    temp.replace(source)
finally:
    temp.unlink(missing_ok=True)
