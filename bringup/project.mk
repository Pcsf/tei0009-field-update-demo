# ==============================================================================
# project.mk — TEI0009 bring-up
#
# The smallest design that proves the board, the cable and the toolchain work
# together: a Nios II printing over the JTAG UART and blinking an LED.
# ==============================================================================

PROJECT_NAME := tei0009_bringup
BUILD_DIR    := build
TOOLCHAIN    := quartus
SRC_ROOT     := .

QUARTUS_PART   := 10CL055YU484C8G
QUARTUS_FAMILY := "Cyclone 10 LP"
QUARTUS_TOP    := top

QUARTUS_QSF_EXTRA := constraints/pins.qsf
QUARTUS_SDC       := constraints/timing.sdc

# Configuration memory. The FPGA boots from the EPCQ16 in AS mode, so the image
# is written through the FPGA over JTAG — hence jic. Compression is not optional
# here: uncompressed, one image is 88% of this device.
FLASH_DEVICE      := EPCQ16
FLASH_FORMAT      := jic
FLASH_COMPRESSION := on

QSYS_SYSTEMS := system/nios_bringup.qsys
QSYS_LANG    := VERILOG

NIOS_APPS          := blink
NIOS_blink_SRC_DIR := sw/blink
NIOS_blink_BSP_SETTINGS := \
    hal.enable_small_c_library=true \
    hal.enable_reduced_device_drivers=true

# Bake the program into the FPGA image's on-chip memory. Quartus has no plugin
# for this board's Arrow USB Blaster, so there is no JTAG debug download to
# deliver the .elf after configuration.
NIOS_MEM_INIT := blink
