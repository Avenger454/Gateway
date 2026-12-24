#!/usr/bin/env python3
"""VPB1 bench log inspection, monitor dump extraction and loss-aware CSV export."""
import argparse
import csv
import pathlib
import re
import struct
import sys
import zlib

HEADER = struct.Struct("<4sHHIIQII")
RECORD = struct.Struct("<QIBBBB16s")
NAMES = {1: "meta", 2: "can_rx", 3: "imu_raw", 4: "adc", 5: "gps_speed",
         6: "gps_fix", 7: "utc", 8: "imu_event", 9: "end"}
FIELDS = ["session", "block", "sequence", "mono_us", "type", "source", "flags",
          "payload_hex", "can_id", "extended", "rtr", "dlc", "can_data",
          "ax_g", "ay_g", "az_g", "gx_dps", "gy_dps", "gz_dps", "imu_delta_us",
          "imu_temp_raw", "imu_header", "adc_v", "gps_mph", "latitude", "longitude",
          "hdop", "satellites", "utc_anchor_unix_us", "event_code", "event_value",
          "end_accepted", "end_dropped", "end_next"]

def extract_monitor(text):
    """Only a complete single dump, with exact offsets; tolerate unrelated lines."""
    sid = None
    data = bytearray()
    expected = None
    complete = False
    for line in text.splitlines():
        line = re.sub(r"\x1b\[[0-9;]*m", "", line).strip()
        begin = re.fullmatch(r"VPLOG BEGIN ([0-9a-fA-F]{16}) (\d+)", line)
        end = re.fullmatch(r"VPLOG END ([0-9a-fA-F]{16})", line)
        part = re.fullmatch(r"VPLOG ([0-9a-fA-F]{8}) ([0-9a-fA-F]+)", line)
        if begin:
            if sid is not None:
                raise ValueError("multiple dumps; use one monitor capture per file")
            sid, expected = begin.group(1).lower(), int(begin.group(2))
        elif end:
            if sid != end.group(1).lower() or expected != len(data) or complete:
                raise ValueError("incomplete or inconsistent dump")
            complete = True
        elif part:
            if sid is None or complete or int(part.group(1), 16) != len(data):
                raise ValueError("missing or out-of-order dump line")
            data.extend(bytes.fromhex(part.group(2)))
            if len(data) > expected:
                raise ValueError("dump exceeds declared length")
    if not complete:
        raise ValueError("no complete VPLOG BEGIN/END capture")
    if len(data) < HEADER.size or HEADER.unpack_from(data)[5] != int(sid, 16):
        raise ValueError("dump session does not match first binary block")
    return bytes(data)

def blocks(data, recover=False, warnings=None):
    """CRC-check header and payload; recovery skips only to another valid block."""
    warnings = warnings if warnings is not None else []
    pos = 0
    while pos < len(data):
        try:
            if len(data) - pos < HEADER.size:
                raise ValueError("truncated header")
            magic, version, width, count, index, session, pc, hc = HEADER.unpack_from(data, pos)
            if magic != b"VPB1" or version != 1 or width != RECORD.size or not 1 <= count <= 127:
                raise ValueError("bad header")
            if zlib.crc32(data[pos:pos+28]) != hc:
                raise ValueError("header CRC")
            end = pos + HEADER.size + count * width
            if end > len(data):
                raise ValueError("truncated payload")
            payload = data[pos+HEADER.size:end]
            if zlib.crc32(payload) != pc:
                raise ValueError("payload CRC")
            records = list(RECORD.iter_unpack(payload))
            if any(r[2] not in NAMES or not r[4] & 0x80 or r[5] > 16 for r in records):
                raise ValueError("invalid record")
        except ValueError as exc:
            if not recover:
                raise ValueError(f"offset {pos}: {exc}") from exc
            nxt = data.find(b"VPB1", pos+1)
            warnings.append(f"offset {pos}: {exc}; skipped {len(data)-pos if nxt<0 else nxt-pos} bytes")
            if nxt < 0:
                break
            pos = nxt
            continue
        yield session, index, records
        pos = end

def row(session, block, rec):
    us, seq, kind, source, flags, n, raw = rec
    p = raw[:n]
    values = dict(session=f"{session:016x}", block=block, sequence=seq,
                  mono_us=us, type=NAMES[kind], source=source, flags=f"0x{flags:02x}",
                  payload_hex=p.hex())
    valid = bool(flags & 1)
    # Strict record sizes protect against malformed but CRC-valid files.
    expected = {1:16, 2:16, 3:16, 4:4, 5:4, 6:16, 7:8, 8:8, 9:16}
    if n != expected[kind]:
        raise ValueError(f"record {seq}: unexpected size {n} for {NAMES[kind]}")
    if kind == 2:
        can_id, dlc, can_flags = struct.unpack_from("<IBB", p)
        values.update(can_id=f"0x{can_id:x}", extended=int(bool(can_flags & 1)),
                      rtr=int(bool(can_flags & 2)), dlc=dlc,
                      can_data="" if can_flags & 2 else p[8:8+min(8,dlc)].hex())
    elif kind == 3:
        ax, ay, az, gx, gy, gz, delta, temp, header = struct.unpack("<6hHbB", p)
        if valid:
            values.update(zip(("ax_g","ay_g","az_g","gx_dps","gy_dps","gz_dps"),
                              [v/8192 for v in (ax,ay,az)]+[v/65.536 for v in (gx,gy,gz)]))
        values.update(imu_delta_us=delta, imu_temp_raw=temp, imu_header=f"0x{header:02x}")
    elif kind in (4,5) and valid:
        value, = struct.unpack("<i", p)
        values["adc_v" if kind==4 else "gps_mph"] = value/(1e6 if kind==4 else 447.04)
    elif kind == 6:
        lat, lon, hdop, sats = struct.unpack_from("<iiiB", p)
        values.update(satellites=sats, hdop=hdop/100 if hdop>=0 else "")
        if valid:
            values.update(latitude=lat/1e7, longitude=lon/1e7)
    elif kind == 7 and valid:
        values["utc_anchor_unix_us"], = struct.unpack("<Q", p)
    elif kind == 8:
        values.update(event_code=p[0], event_value=struct.unpack_from("<I",p,4)[0])
    elif kind == 9:
        values["end_accepted"], values["end_dropped"], values["end_next"] = struct.unpack_from("<III",p)
    return values

def inspect(data, recover, output=None):
    warnings = []
    summaries = {}
    records = 0
    for session, index, batch in blocks(data,recover,warnings):
        st = summaries.setdefault(session,dict(blocks=0,next_block=0,next_seq=0,
                                  block_gaps=0,seq_gaps=0,reordered=0,records=0,end=False,
                                  end_dropped=None,can=[0,0,0],imu=0))
        if index < st["next_block"]:
            warnings.append(f"{session:016x}: duplicate/reordered block {index}")
        else:
            st["block_gaps"] += index-st["next_block"]
            st["next_block"]=index+1
        st["blocks"]+=1
        for rec in batch:
            v=row(session,index,rec)
            seq=rec[1]
            if st["end"]:
                warnings.append(f"{session:016x}: record after end marker")
            if seq < st["next_seq"]:
                st["reordered"]+=1
            else:
                st["seq_gaps"]+=seq-st["next_seq"]
                st["next_seq"]=seq+1
            st["records"]+=1
            if rec[2]==2 and 1<=rec[3]<=3:
                st["can"][rec[3]-1]+=1
            elif rec[2]==3:
                st["imu"]+=1
            elif rec[2]==9:
                st["end"]=True
                st["end_dropped"]=v["end_dropped"]
                if seq!=v["end_next"] or v["end_accepted"]+v["end_dropped"]!=seq:
                    warnings.append(f"{session:016x}: inconsistent end marker counts")
                if v["end_dropped"]!=st["seq_gaps"]:
                    warnings.append(f"{session:016x}: sequence gaps differ from producer drops")
            if output:
                output.writerow(v)
            records+=1
    if not records:
        raise ValueError("no valid records")
    for session, st in summaries.items():
        print(f"BENCH {session:016x} blocks={st['blocks']} records={st['records']} CAN={st['can']} "
              f"IMU={st['imu']} block_gaps={st['block_gaps']} seq_gaps={st['seq_gaps']} "
              f"reordered={st['reordered']} end={st['end']} producer_drops={st['end_dropped']}")
        if not st["end"]:
            warnings.append(f"{session:016x}: missing end marker; tail may be incomplete")
        if st["seq_gaps"] or st["block_gaps"] or st["reordered"]:
            warnings.append(f"{session:016x}: capture has sequence/block discrepancies")
    for warning in warnings:
        print("WARNING:",warning,file=sys.stderr)
    return bool(warnings)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=pathlib.Path)
    parser.add_argument("--monitor", action="store_true", help="extract one VPLOG text dump")
    parser.add_argument("--binary", type=pathlib.Path, help="save extracted binary (new file)")
    parser.add_argument("--csv", type=pathlib.Path, help="export all validated records (new file)")
    parser.add_argument("--recover", action="store_true", help="salvage CRC-valid blocks and warn of losses")
    args=parser.parse_args()
    try:
        data=extract_monitor(args.input.read_text(errors="replace")) if args.monitor else args.input.read_bytes()
        # Validate before creating outputs, so malformed inputs do not create a
        # deceptively complete CSV. Full files may be large; two sequential passes.
        bad=inspect(data,args.recover)
        if args.binary:
            with args.binary.open("xb") as f:
                f.write(data)
        if args.csv:
            with args.csv.open("x",newline="",encoding="utf-8") as f:
                out=csv.DictWriter(f,fieldnames=FIELDS);out.writeheader()
                for session,index,records in blocks(data,args.recover):
                    for rec in records:
                        out.writerow(row(session,index,rec))
        return 2 if bad else 0
    except (ValueError,OSError) as exc:
        print("ERROR:",exc,file=sys.stderr)
        return 1

if __name__=="__main__":
    sys.exit(main())
