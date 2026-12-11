#!/usr/bin/env bash
# Re-download the Trenz TEI0009 vendor documents. They are not committed —
# vendor/SHA256SUMS pins the exact files this repo was written against.
set -euo pipefail
cd "$(dirname "$0")"

BASE='https://shop.trenz-electronic.de/trenzdownloads/Trenz_Electronic'
BOARD="$BASE/Development_Boards/TEI0009"

mkdir -p doc pcn hw_design reference_designs

get() { echo "  $2"; curl -sSL --fail --max-time 300 -o "$2" "$1"; }

get "$BOARD/REV02/Documents/SCH-TEI0009-02-055-8CA.PDF" doc/SCH-TEI0009-02-055-8CA.pdf
get "$BOARD/REV02/Documents/SCH-TEI0009-02-055-8C.PDF"  doc/SCH-TEI0009-02-055-8C.pdf
get "$BOARD/REV02/Documents/SCH-TEI0009-02-PHIQ2R.PDF"  doc/SCH-TEI0009-02-PHIQ2R.pdf
get "$BOARD/REV02/Documents/AD-TEI0009-02-055-8CA.PDF"  doc/AD-TEI0009-02-055-8CA.pdf
get "$BOARD/REV02/Documents/AD-TEI0009-02-055-8C.PDF"   doc/AD-TEI0009-02-055-8C.pdf
get "$BOARD/REV02/Documents/AD-TEI0009-02-PHIQ2R.PDF"   doc/AD-TEI0009-02-PHIQ2R.pdf
get "$BOARD/REV02/Documents/3DT-TEI0009-02.PDF"         doc/3DT-TEI0009-02.pdf
get "$BOARD/REV02/Documents/3DB-TEI0009-02.PDF"         doc/3DB-TEI0009-02.pdf
get "$BOARD/REV02/HW_Design/STP-TEI0009-02.zip"         hw_design/STP-TEI0009-02.zip

get "$BOARD/Reference_Design/18.0/C10LP_REFKIT_DEMO/C10LP_Refkit__Demo_v2.zip"    reference_designs/C10LP_Refkit_Demo_v2.zip
get "$BOARD/Reference_Design/18.0/C10LP_REFKIT_DEMO/C10LP%20Refkit%20User%20Guide.pdf" doc/C10LP_Refkit_User_Guide.pdf
get "$BOARD/Reference_Design/17.1/verilog_tetris/verilog_tetris.zip"              reference_designs/verilog_tetris.zip

get "$BOARD/PCN/PCN-20190829%20TEI0009-02%20Under%20Voltage%20Protection%20Change-v7-20190905_0849.pdf" pcn/PCN-20190829-undervoltage-protection.pdf
get "$BOARD/PCN/PCN-20220609%20TEI0009-02%20HyperRAM%20Change.pdf"                pcn/PCN-20220609-hyperram.pdf
get "$BOARD/PCN/PCN-20250327%20TEI0009-02%20to%20TEI0009-03%20Hardware%20Revision%20Change.pdf" pcn/PCN-20250327-rev02-to-rev03.pdf

get "$BASE/Pinout/TEI0009_series_pinout_tracelength.xlsx" doc/TEI0009_series_pinout_tracelength.xlsx

echo
sha256sum -c SHA256SUMS
