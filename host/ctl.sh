#!/bin/sh
# Sends one control-channel verb and prints the reply.
# UPDATE answers twice: once immediately, once when the install finishes, so it
# waits longer and keeps listening. Contract: doc/icd_control_channel.org
set -eu

BOARD="${BOARD:-192.168.1.50}"
PORT="${PORT:-6100}"
VERB="${1:?usage: ctl.sh STATUS|UPDATE|SWITCH|GOLDEN}"

case "$VERB" in
    [Uu][Pp][Dd][Aa][Tt][Ee]) replies=2; wait=900 ;;
    *)                        replies=1; wait=5   ;;
esac

exec python3 - "$BOARD" "$PORT" "$VERB" "$replies" "$wait" <<'PY'
import socket, sys
host, port, verb, replies, wait = sys.argv[1], int(sys.argv[2]), sys.argv[3], int(sys.argv[4]), float(sys.argv[5])
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.settimeout(wait)
s.sendto(verb.encode(), (host, port))
for _ in range(replies):
    try:
        print(s.recvfrom(512)[0].decode(errors="replace").strip(), flush=True)
    except socket.timeout:
        print("<no reply>", flush=True); sys.exit(1)
PY
