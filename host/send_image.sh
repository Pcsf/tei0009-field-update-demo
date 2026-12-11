#!/usr/bin/env bash
# Wraps a raw image in the loader's header and writes it to stdout.
#
#   host/send_image.sh image.rbf | juart-terminal
#
# The CRC comes from gzip: its trailer is the CRC-32 of the uncompressed data
# followed by that data's length, both little-endian. It is the only CRC-32
# that base tools will produce, and it is the same polynomial the board uses.
set -euo pipefail

img=${1:?usage: send_image.sh <image>}
len=$(stat -c%s "$img")

le32() {
    local v=$1
    printf "$(printf '\\x%02x\\x%02x\\x%02x\\x%02x' \
        $((v & 0xff)) $(((v >> 8) & 0xff)) $(((v >> 16) & 0xff)) $(((v >> 24) & 0xff)))"
}

printf 'IMG1'
le32 "$len"
gzip -c -n "$img" | tail -c 8 | head -c 4
cat "$img"
