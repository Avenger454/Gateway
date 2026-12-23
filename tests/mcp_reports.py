"""Isolated CAN2 only. Exercise live console reports with finite simulator traffic."""
import argparse
import re
import time
import serial


def check(ok, detail):
    if not ok:
        raise RuntimeError(detail)


def query(port, command):
    port.write((command + "\n").encode())
    time.sleep(0.2)
    reply = port.read(12000).decode(errors="replace").replace("\r", "")
    check(reply and "ERR " not in reply, (command, reply))
    return reply


def report(gateway, command):
    text = query(gateway, command)
    rows = re.findall(r"CAN([23]) rate=([^\n]+)", text)
    expected = [command[3]] if command in ("can2 status", "can3 status") else ["2", "3"]
    check([n for n, _ in rows] == expected, text)
    if len(expected) == 2:
        check(re.search(r"MCP schedule=.* productive_passes=\d+\nCS1 GPIO", text), text)
    for _, line in rows:
        check(" REC=" in line and "queue_drops=" in line and "bench=" in line, line)
    return [dict(re.findall(r"(\w+)=(\d+)", line)) for _, line in rows]


def wait_idle(sim):
    for _ in range(20):
        status = query(sim, "status")
        if "running=0 pending=0" in status:
            return status
    raise RuntimeError(status)


def run(gateway, sim):
    time.sleep(3)
    for port in gateway, sim:
        port.reset_input_buffer()
    check("Firmware " in query(gateway, "version"), "Wrong Gateway port")
    check("active=0 driver_noack=0 pending=0" in query(gateway, "dash status"), "Gateway TX active")
    check("CAN2 active=500 kbps" in query(gateway, "config"), "Expected CAN2 at 500 kbps")
    check("profile=bench ready=1 running=0 pending=0 bitrate=500 rate=10 " in query(sim, "status"),
          "Expected stopped simulator bench at 500 kbps, rate 10")
    for cmd in ("diag off", "can log off", "can2 log off", "can bench off"):
        query(gateway, cmd)
    try:
        for cmd in ("profile drive", "scenario cruise", "rate 180"):
            check("OK" in query(sim, cmd), cmd)
        for cmd in ("quiet", "vehicle status", "can2 status", "can3 status", "mcp report", "can all"):
            query(gateway, "can stats clear")
            query(sim, "reset")
            check("OK started" in query(sim, "count 1080"), "Finite start failed")
            for _ in range(5):
                time.sleep(0.68)
                if cmd == "quiet":
                    time.sleep(0.32)
                elif cmd == "vehicle status":
                    check("g42=fresh" in query(gateway, cmd), "Missing cruise telemetry")
                else:
                    report(gateway, cmd)
            status = wait_idle(sim)
            check("attempts=1080 submitted=1080 tx_ok=1080 tx_failed=0 rejected=0" in status, status)
            time.sleep(0.3)
            can2, can3 = report(gateway, "can all")
            print(cmd, "CAN2", can2["frames"], "max gap us", can2["service_max_us"], flush=True)
            check(can2["frames"] == "1080" and can3["frames"] == "0", (can2, can3))
            for row in can2, can3:
                for key in ("overflow_events", "queue_drops", "spi_errors", "suspect_reads"):
                    check(row[key] == "0", (cmd, key, row))
    finally:
        sim.write(b"stop\n")
        wait_idle(sim)
        query(sim, "profile bench")
        query(sim, "rate 10")
        print(wait_idle(sim))
        print(query(gateway, "dash status"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gateway", required=True)
    parser.add_argument("--simulator", required=True)
    parser.add_argument("--isolated", required=True, action="store_true",
                        help="Confirm isolated simulator to CAN2 only, no vehicle connected")
    args = parser.parse_args()
    with serial.Serial(args.gateway, 115200, timeout=0.12) as gw, \
         serial.Serial(args.simulator, 115200, timeout=0.12) as simulator:
        run(gw, simulator)
