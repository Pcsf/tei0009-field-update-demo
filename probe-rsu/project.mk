# ==============================================================================
# project.mk — remote update licence probe
#
# Built only to find out whether Quartus Prime Lite emits a programming file for
# a design containing the Remote Update IP driven from a Nios V. The design does
# nothing; its clocks are nominal.
# ==============================================================================

PROJECT_NAME := probe_rsu
BUILD_DIR    := build
TOOLCHAIN    := quartus
SRC_ROOT     := .

QUARTUS_PART   := 10CL055YU484C8G
QUARTUS_FAMILY := "Cyclone 10 LP"
QUARTUS_TOP    := top

QSYS_SYSTEMS := system/probe_rsu.qsys
QSYS_LANG    := VERILOG
