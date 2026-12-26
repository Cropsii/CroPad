"""Small independent check of the short items and offsets in the shipped HID report."""
import re
from pathlib import Path
src=Path('src/record.inc').read_text()
def extract(s):
    return bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})(?=,|})',s))
data=extract(src.splitlines()[1])
entry=next(s for s in src.splitlines() if s.startswith('{0x206,'))
assert data in extract(entry) and len(data)>32
offset=8
pos=0
g={}
usage=[]
fields=[]
while pos<len(data):
    h=data[pos]
    size=(0,1,2,4)[h&3]
    assert pos+1+size<=len(data) and h!=0xfe
    value=int.from_bytes(data[pos+1:pos+size+1],'little')
    pos+=1+size
    kind=(h>>2)&3
    key=h>>4
    if kind==1:
        g[key]=value
        if key==8:assert value==1
    elif kind==2:
        if key==0:usage.append(value)
        if key==1:start=value
        if key==2:usage.extend(range(start,value+1))
    elif kind==0:
        if key==10:assert g[0]==1 and usage==[5] and value==1
        if key==8:
            count=g[9]
            width=g[7]
            assert g[8]==1
            if not (value&1):
                assert count==len(usage)
                for k,u in enumerate(usage):
                    fields.append((offset+width*k,g[0],u,width,g[1],g[2],value))
            offset+=count*width
        usage=[]
assert offset==64
assert fields==([(8+i,9,i+1,1,0,1,2) for i in range(12)]
                +[(24,1,0x39,4,0,7,0x42)]
                +[(32+8*i,1,v,8,0,255,2) for i,v in enumerate([0x30,0x31,0x33,0x34])])
print("OK HID descriptor and SDP payload: 8 bytes with ID 1, 12 buttons, nullable hat and 4 axes")
