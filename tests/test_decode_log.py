import importlib.util
import pathlib
import struct
import zlib
import contextlib
import io

path=pathlib.Path(__file__).resolve().parents[1]/"tools/decode_log.py"
spec=importlib.util.spec_from_file_location("decode_log",path)
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)

def record(seq, kind, src, p):
    return struct.pack("<QIBBBB16s",1000+seq,seq,kind,src,0x80,len(p),p)

def block(index, records):
    payload=b"".join(records)
    h=struct.pack("<4sHHIIQI",b"VPB1",1,32,len(records),index,1234,zlib.crc32(payload))
    return h+struct.pack("<I",zlib.crc32(h))+payload

meta=record(0,1,0,bytes(16))
can=record(1,2,2,struct.pack("<IBB2x8s",0x321,8,0,b"12345678"))
end=record(2,9,0,struct.pack("<IIII",2,0,2,0))
a=block(0,[meta,can]);b=block(1,[end]);data=a+b
with contextlib.redirect_stdout(io.StringIO()),contextlib.redirect_stderr(io.StringIO()):
    assert not m.inspect(data,False)
    assert m.inspect(data[:-1],True)
    assert m.inspect(a[:40]+b,True)
    assert m.inspect(a,False)
    try:
        m.inspect(data[:-1],False)
        assert False
    except ValueError: pass
r=m.row(1234,0,list(m.blocks(data))[0][2][1])
assert r["can_id"]=="0x321" and r["can_data"]=="3132333435363738"
lines=[f"VPLOG BEGIN {1234:016x} {len(data)}"]+[f"VPLOG {i:08x} {data[i:i+64].hex()}" for i in range(0,len(data),64)]+[f"VPLOG END {1234:016x}"]
assert m.extract_monitor("\n".join(lines))==data
try:
    m.extract_monitor("\n".join(lines[:2]+lines[3:]))
    assert False
except ValueError: pass
print("PASS Python log decoder, CRC recovery, sequence/end warnings and monitor extraction")
