#!/bin/sh
# Drives malformed, oversized and flooded traffic at the control port, then
# reads the flash-activity counters back. Each injection is named so the result
# is an observation rather than an assertion. Contract:
# doc/icd_control_channel.org § Bad weather and § Security posture
set -eu
BOARD="${BOARD:-192.168.1.50}"
PORT="${PORT:-6100}"

exec python3 - "$BOARD" "$PORT" <<'PY'
import socket, sys, time

host, port = sys.argv[1], int(sys.argv[2])
dest = (host, port)

def ask(payload, wait=3.0):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(wait)
    try:
        s.sendto(payload, dest)
        return s.recvfrom(2048)[0].decode(errors="replace").strip()
    except socket.timeout:
        return "<no reply>"
    except OSError as e:
        return f"<send failed: {e}>"
    finally:
        s.close()

def status():
    return ask(b"STATUS", 5.0)

def counters(line):
    return {k: v for k, v in (f.split("=", 1) for f in line.split() if "=" in f)
            if k in ("cfg_erase", "cfg_write", "stg_erase", "stg_write", "refused")}

base = status()
print("baseline :", base)
before = counters(base)
print()

malformed = [
    ("empty datagram",            b""),
    ("single NUL",                b"\x00"),
    ("NUL inside a verb",         b"STA\x00TUS"),
    ("high bytes",                bytes(range(0x80, 0x90))),
    ("control characters",        bytes(range(1, 16))),
    ("partial verb",              b"STAT"),
    ("verb plus suffix",          b"STATUSX"),
    ("verb then binary",          b"STATUS\x01\x02\x03"),
    ("whitespace only",           b"   \t  \r\n"),
    ("leading whitespace verb",   b"\t   STATUS"),
    ("many separators",           b"STATUS" + b" " * 40),
    ("newlines only",             b"\n\n\n\n"),
    ("lowercase with junk",       b"status;GOLDEN"),
    ("two verbs one datagram",    b"STATUS\nGOLDEN"),
    ("format-string bait",        b"%s%s%s%n"),
    ("verb-shaped, unknown",      b"ERASE"),
    ("longest legal, unknown",    b"S" * 64),
]
print("== malformed ==")
for name, payload in malformed:
    print(f"  {name:26} -> {ask(payload)}")
print()

print("== oversized ==")
for n in (65, 100, 512, 1400, 2000, 8000, 65507):
    payload = b"STATUS" + b"A" * (n - 6)
    print(f"  {n:6} bytes                -> {ask(payload)}")
print()

print("== flood ==")
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sent = 0
t0 = time.time()
for i in range(5000):
    try:
        s.sendto(b"STATUS" if i % 3 else b"UPDATE" if i % 7 else b"\xff" * 32, dest)
        sent += 1
    except OSError:
        pass
s.close()
print(f"  {sent} datagrams in {time.time()-t0:.1f}s (mixed STATUS/UPDATE/binary)")
time.sleep(3)
print("  board after flood       ->", status())
print()

after_line = status()
after = counters(after_line)
print("after    :", after_line)
print()
print("== flash activity ==")
ok = True
for k in ("cfg_erase", "cfg_write", "stg_erase", "stg_write", "refused"):
    same = before.get(k) == after.get(k)
    ok = ok and same
    print(f"  {k:10} {before.get(k):>6} -> {after.get(k):>6}  {'unchanged' if same else 'CHANGED'}")
print()
print("RESULT:", "no flash activity, board alive" if ok and "OK STATUS" in after_line
      else "REGRESSION - inspect above")
sys.exit(0 if ok and "OK STATUS" in after_line else 1)
PY
