# ==============================================================================
# project.mk — Triple-Speed Ethernet licence probe
#
# Built only to find out what Quartus Prime Lite does with an unlicensed TSE:
# refuse, warn, or emit a time-limited bitstream. The design is not wired to run
# and its clocks are deliberately wrong.
# ==============================================================================

PROJECT_NAME := probe_tse
BUILD_DIR    := build
TOOLCHAIN    := quartus
SRC_ROOT     := .

QUARTUS_PART   := 10CL055YU484C8G
QUARTUS_FAMILY := "Cyclone 10 LP"
QUARTUS_TOP    := top

QSYS_SYSTEMS := system/probe_tse.qsys
QSYS_LANG    := VERILOG
