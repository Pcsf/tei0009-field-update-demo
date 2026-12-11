# ==============================================================================
# project.mk — field-update design
#
# Two toolchains over one source tree, selected by editing TOOLCHAIN: ghdl to
# simulate, quartus to build. The testbench directory is part of the source list
# only when simulating.
# ==============================================================================

PROJECT_NAME := updater
BUILD_DIR    := build
SRC_ROOT     := .

TOOLCHAIN    := quartus

# ── Simulation ────────────────────────────────────────────────────────────────
GHDL_STD := 08
GHDL_TOP := asmi_avalon_tb
# The testbench prints this only after every check has run, so a run that stops
# early fails `make test` instead of passing it.
TEST_PASS_PATTERN := ALL TESTS PASSED

# ── Device ────────────────────────────────────────────────────────────────────
QUARTUS_PART   := 10CL055YU484C8G
QUARTUS_FAMILY := "Cyclone 10 LP"
QUARTUS_TOP    := top

# Without these the clock input is placed on an arbitrary pin, the design
# configures cleanly, and nothing ever runs.
QUARTUS_QSF_EXTRA := constraints/pins.qsf constraints/remote_update.qsf
QUARTUS_SDC       := constraints/timing.sdc

# ── Configuration memory ──────────────────────────────────────────────────────
# The EPCQ16 is the only device this board configures from. Compression is not
# an optimisation here: two images have to share 2 MiB.
FLASH_DEVICE      := EPCQ16
# The page-aware POF is converted to Intel HEX, then wrapped as raw data in the
# JIC. This preserves the POF's factory page at address zero; Quartus otherwise
# forces a JIC factory page to 0x20 and produces an image this board cannot boot.
MANUFACTURING_POF := recovery.pof
MANUFACTURING_HEX := build/config/recovery.hexout
FLASH_IMAGE       := images/recovery.jic
FLASH_COF         := images/manufacturing_jic.cof
FLASH_COF_DEPS    := $(MANUFACTURING_HEX)
FLASH_COMPRESSION := on

# ── Platform Designer ─────────────────────────────────────────────────────────
# The system instantiates this project's own asmi_avalon component, which
# Platform Designer only finds when its directory is on the search path.
QSYS_SYSTEMS     := system/updater_sys.qsys

# The script is the source of record; the .qsys is built from it.
QSYS_updater_sys_SCRIPT := system/build_system.tcl
QSYS_LANG        := VERILOG
QSYS_SEARCH_PATH := ip/asmi_avalon ip/liteeth_mac

# Platform Designer copies component HDL when it generates, so the sources have
# to be dependencies of generation or the design synthesises stale copies.
QSYS_DEPS := \
    rtl/asmi_avalon.vhd \
    rtl/liteeth_mac_wrapper.vhd \
    ../ip/liteeth/liteeth_mac.v

# ── Nios V software ───────────────────────────────────────────────────────────
NIOSV_APPS                 := flashprobe
NIOSV_CMAKE                := scripts/niosv_cmake.sh
NIOSV_flashprobe_SRC_DIR   := sw/flashprobe
NIOSV_flashprobe_INCS      := sw/lwip_port ../vendor/lwip/src/include

# The CSR instructions left the base RISC-V I extension in binutils 2.38, and
# the processor IP hardcodes the -march the BSP's crt0.S is assembled against.
NIOSV_flashprobe_BSP_SETTINGS := \
    hal.make.cflags_user_flags=-march=rv32ia_zicsr \
    hal.enable_reduced_device_drivers=true

# The name must match the memory's initializationFileName in the system, and the
# range must be that memory's.
# Built twice from one source: the recovery image and the field-updatable one
# differ only in what they report themselves to be. Edit this to 1 and rebuild
# to produce the payload, the same way TOOLCHAIN is edited rather than passed
# on the command line. CONSOLE_DIAGNOSTICS is one only for an attended
# acceptance probe; unattended builds set it to zero so a detached JTAG UART
# can never stop the updater.
NIOSV_flashprobe_DEFINES := \
    IMAGE_IS_PAYLOAD=0 RECONFIGURE_ON_START=0 RECEIVE_TEST=0 LOADER_MODE=0 \
    BENCH_BYTES=0 ARM_HANDOVER=0 ARBITER_PROBE=0 APPLICATION_HANG_BEFORE_ACCEPT=0 \
    TFTP_PROBE=0 STAGING_PROBE=0 PIPELINE_PROBE=0 PIPELINE_STAGE_ONLY=0 \
    BOOTSTATE_PAUSE_AFTER_ERASE=0 PIPELINE_PAUSE_BEFORE_COMMIT=0 \
    APPLICATION_ERASE_PASSES=1 APPLICATION_PROGRAM_REPEATS=1 \
    ASMI_POWER_CUT_TRACE=0 \
    PROTECTED_REGION_PROBE=0 \
    CONSOLE_DIAGNOSTICS=0

NIOSV_MEM_INIT      := flashprobe
NIOSV_MEM_INIT_HEX  := updater_ram.hex
NIOSV_MEM_INIT_BASE := 0x0
NIOSV_MEM_INIT_END  := 0x2FFFF

# Design before testbench when simulating; the testbench is not a synthesis
# source, so it is left out of the list entirely when building for the device.
ifeq ($(TOOLCHAIN),ghdl)
VHDL_SRCS_DIR := rtl tb
else
VHDL_SRCS_DIR := rtl hdl
endif
