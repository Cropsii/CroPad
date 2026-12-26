"""Check calibration and extended Bluetooth packet integrity independently."""
import subprocess,zlib
data=subprocess.check_output(['./build/ds'],text=True)
packets=[]
for line in data.splitlines():
    if not line.startswith('WIRE '):
        print(line)
        continue
    raw=bytes.fromhex(line[5:])
    assert zlib.crc32(raw[:-4])==int.from_bytes(raw[-4:],'little')
    packets.append(raw)
assert list(map(len,packets))==[42,79]
packet=packets[1]
def point(offset):
    word=int.from_bytes(packet[offset+1:offset+4],'little')
    return word&4095,word>>12
assert point(38)==(0,0) and point(42)==(1919,941)
print("OK independent calibration/input CRC32 and both touch coordinates")
