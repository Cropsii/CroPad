"""Extract only PAF stubs referenced by the UI object (no global SDK changes)."""
from pathlib import Path
import subprocess

nm = subprocess.check_output(["arm-vita-eabi-nm", "-u", "build/paf.o"], text=True)
needed = {line.split()[-1] for line in nm.splitlines()}
data = Path("build/paf/imports.yml").read_text().split("  ScePaf:\n", 1)[1]
output = ["version: 2", "firmware: 3.60", "modules:", "  ScePaf:", "    libraries:"]
for line in data.splitlines():
    if not line.strip() or line.strip()=="libraries:":
        continue
    depth = len(line) - len(line.lstrip())
    if depth < 6:
        break
    if depth == 6:
        library = [line]
        category = []
    elif depth == 8:
        if line.strip() in ("functions:", "variables:"):
            category = [line]
        else:
            library.append(line)
    elif line.strip().split(":")[0] in needed:
        output.extend(library + category + [line])
        library, category = [], []
Path("build/paf.yml").write_text("\n".join(output) + "\n")
