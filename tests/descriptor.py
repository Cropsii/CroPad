"""Optional independent parser test. Run in the source root with hid-tools installed."""
from hidtools.hid import ReportDescriptor
from pathlib import Path
import re
line = Path('src/record.inc').read_text().splitlines()[1]
data = bytes(int(x,16) for x in re.findall(r'0x[0-9a-f]{2}',line))
d = ReportDescriptor.from_bytes(data)
assert len(d.input_reports)==1
r=d.input_reports[1]
assert r.size==8
names=[f.usage_name for f in r.fields]
assert names[:12]==['B%d'%i for i in range(1,13)]
assert names[-4:]==['X','Y','Rx','Ry']
assert r.fields[13].start==24 and r.fields[13].logical_max==7
print('OK hid-tools: report ID 1, 8 bytes, 12 buttons, hat, X/Y/Rx/Ry')
