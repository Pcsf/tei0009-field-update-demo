#!/usr/bin/env bash
# Publish the deterministic ISC-12 fixtures and, optionally, an update pair.
set -euo pipefail

root=${TFTP_ROOT:-/srv/tftp}
if (( $# != 0 && $# != 2 )); then
    echo "usage: $0 [UPDATE.SHA UPDATE.BIN]" >&2
    exit 2
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

probe() {
    local lines=$1 out=$2 i text
    : > "$out"
    for ((i = 1; i <= lines; i++)); do
        case $i in
            1)  text="L$(printf '%02d' "$i") TFTP probe file" ;;
            16) text="L$(printf '%02d' "$i") <<< END BLOCK 1" ;;
            17) text="L$(printf '%02d' "$i") <<< START BLOCK 2" ;;
            32) text="L$(printf '%02d' "$i") <<< END BLOCK 2" ;;
            *)  text="L$(printf '%02d' "$i") ..............." ;;
        esac
        printf '%-31.31s\n' "$text" >> "$out"
    done
}

probe 24 "$tmp/probe.txt"
probe 32 "$tmp/probe_1024.txt"
[[ $(stat -c %s "$tmp/probe.txt") == 768 ]]
[[ $(stat -c %s "$tmp/probe_1024.txt") == 1024 ]]

sudo install -d -m 0755 "$root"
sudo install -m 0644 "$tmp/probe.txt" "$tmp/probe_1024.txt" "$root/"

if (( $# == 2 )); then
    sudo install -m 0644 "$1" "$root/update.sha"
    sudo install -m 0644 "$2" "$root/update.bin"
fi

python - "$root" <<'PY'
import hashlib, pathlib, sys, zlib
root = pathlib.Path(sys.argv[1])
for name in ("probe.txt", "probe_1024.txt", "update.sha", "update.bin"):
    path = root / name
    if path.exists():
        data = path.read_bytes()
        print(f"{name}: {len(data)} bytes, CRC32 {zlib.crc32(data):08x}, "
              f"SHA256 {hashlib.sha256(data).hexdigest()}")

manifest_path = root / "update.sha"
image_path = root / "update.bin"
if manifest_path.exists() and image_path.exists():
    fields = dict(line.split(maxsplit=1)
                  for line in manifest_path.read_text().splitlines()
                  if line.strip())
    image = image_path.read_bytes()
    if (fields.get("manifest") != "1" or
            int(fields.get("length", "-1")) != len(image) or
            fields.get("sha256") != hashlib.sha256(image).hexdigest()):
        raise SystemExit("published manifest does not match update.bin")
    print("manifest length and SHA256 match update.bin")
PY

echo "Serve $root with a TFTP daemon; the acceptance build uses 192.168.1.215."
