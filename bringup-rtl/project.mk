# ==============================================================================
# project.mk — TEI0009 RTL smoke test
#
# Clock, pins and configuration, with no processor and no reset in the way.
# When the Nios II bring-up shows nothing, this says whether the board and the
# toolchain are the problem or the software is.
# ==============================================================================

PROJECT_NAME := tei0009_rtl_blink
BUILD_DIR    := build
TOOLCHAIN    := quartus
SRC_ROOT     := .

QUARTUS_PART   := 10CL055YU484C8G
QUARTUS_FAMILY := "Cyclone 10 LP"
QUARTUS_TOP    := top

QUARTUS_QSF_EXTRA := constraints/pins.qsf
QUARTUS_SDC       := constraints/timing.sdc
