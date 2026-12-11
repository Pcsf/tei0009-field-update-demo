# Field-update system: a Nios V, the remote update controller that chooses which
# page the device configures from, and the ASMI path that writes that page.
#
# The wrapper and the ASMI IP are both in here, joined by one conduit, so
# nothing about the configuration-device path crosses into the top level except
# the physical pins the ASMI IP owns.
package require -exact qsys 16.0

create_system updater_sys
set_project_property DEVICE_FAMILY {Cyclone 10 LP}
set_project_property DEVICE {10CL055YU484C8G}

add_instance clock_in altera_clock_bridge
set_instance_parameter_value clock_in EXPLICIT_CLOCK_RATE {25000000.0}

add_instance reset_in altera_reset_bridge
set_instance_parameter_value reset_in SYNCHRONOUS_EDGES {none}

add_instance cpu intel_niosv_m
set_instance_parameter_value cpu enableDebug {1}
set_instance_parameter_value cpu numGpr {32}
set_instance_parameter_value cpu resetSlave {ram.s1}
set_instance_parameter_value cpu resetOffset {0}

add_instance ram altera_avalon_onchip_memory2
# lwIP's packet pools and the complete updater share this memory with the
# program. 192 KiB leaves room for the manifest, SHA-256 and staging drivers
# without moving any existing peripheral: the next mapped agent starts at
# 0x80000.
set_instance_parameter_value ram memorySize {196608}
set_instance_parameter_value ram initMemContent {1}
set_instance_parameter_value ram useNonDefaultInitFile {1}
set_instance_parameter_value ram initializationFileName {updater_ram.hex}

add_instance jtag_uart altera_avalon_jtag_uart

# Software owns D16 through bit 11. The other bits drive unused user LEDs low;
# D17 is deliberately kept outside Platform Designer as an RTL-only control.
add_instance software_led altera_avalon_pio
set_instance_parameter_value software_led width {12}
set_instance_parameter_value software_led direction {Output}

# Conservative single-bit SPI access to the non-bootable IS25LP128F staging
# flash. IO2/WP# and IO3/HOLD# are held high at the top level.
add_instance staging_spi altera_avalon_spi
set_instance_parameter_value staging_spi clockPhase {0}
set_instance_parameter_value staging_spi clockPolarity {0}
set_instance_parameter_value staging_spi dataWidth {8}
set_instance_parameter_value staging_spi lsbOrderedFirst {false}
set_instance_parameter_value staging_spi masterSPI {true}
set_instance_parameter_value staging_spi numberOfSlaves {1}
set_instance_parameter_value staging_spi targetClockRate {6250000}

# Committed open-source MAC.  Its component exposes a 256 KiB AXI-Lite slave;
# Platform Designer adapts the Nios V data manager to it and relocates the
# core's local map at the base address below.
add_instance liteeth liteeth_mac_wrapper

add_instance ru altera_avalon_remote_update_controller
set_instance_parameter_value ru DEVICE_FAMILY {Cyclone 10 LP}
set_instance_parameter_value ru is_epcq {1}
# Without this the controller has no write path to the core, so the boot page
# address cannot be set — which is the whole point of instantiating it.
set_instance_parameter_value ru m_support_write_config_check {1}

# The controller is the Avalon face of remote update; the core is what actually
# talks to the configuration logic. They pair conduit for conduit.
add_instance ruc altera_remote_update_core
set_instance_parameter_value ruc DEVICE_FAMILY {Cyclone 10 LP}
set_instance_parameter_value ruc m_support_write_config_check {1}

add_instance asmi altera_asmi_parallel
set_instance_parameter_value asmi DEVICE_FAMILY {Cyclone 10 LP}
set_instance_parameter_value asmi EPCS_TYPE {EPCQ16}
set_instance_parameter_value asmi PAGE_SIZE {256}
set_instance_parameter_value asmi gui_read_rdid {1}
set_instance_parameter_value asmi gui_read_status {1}
set_instance_parameter_value asmi gui_write {1}
set_instance_parameter_value asmi gui_page_write {1}
set_instance_parameter_value asmi gui_wren {1}
set_instance_parameter_value asmi gui_sector_erase {1}
# 0, not 1: the parameter means "route the ASMI pins to the top level". Left at
# 1 the IP hands them out and the design must instantiate the device primitive
# itself, which the VHDL component library does not declare.
set_instance_parameter_value asmi gui_use_asmiblock {0}

# The writable window. Golden sits below WRITE_FLOOR and is unreachable from
# software by construction; everything above it — the application slot and the
# boot-state sector at the end of the device — is the updater's to write.
add_instance asmi_bridge asmi_avalon
set_instance_parameter_value asmi_bridge WRITE_FLOOR {1048576}
set_instance_parameter_value asmi_bridge WRITE_CEIL {2097152}

add_connection clock_in.out_clk/cpu.clk
add_connection clock_in.out_clk/ram.clk1
add_connection clock_in.out_clk/jtag_uart.clk
add_connection clock_in.out_clk/software_led.clk
add_connection clock_in.out_clk/staging_spi.clk
add_connection clock_in.out_clk/liteeth.sys_clock
add_connection clock_in.out_clk/ru.clk
add_connection clock_in.out_clk/asmi_bridge.clk

add_connection reset_in.out_reset/cpu.reset
add_connection reset_in.out_reset/ram.reset1
add_connection reset_in.out_reset/jtag_uart.reset
add_connection reset_in.out_reset/software_led.reset
add_connection reset_in.out_reset/staging_spi.reset
add_connection reset_in.out_reset/liteeth.sys_reset
add_connection reset_in.out_reset/ru.reset
add_connection reset_in.out_reset/asmi_bridge.reset

add_connection cpu.instruction_manager/ram.s1
set_connection_parameter_value cpu.instruction_manager/ram.s1 baseAddress {0x00000000}
add_connection cpu.instruction_manager/cpu.dm_agent
set_connection_parameter_value cpu.instruction_manager/cpu.dm_agent baseAddress {0x00080000}

add_connection cpu.data_manager/ram.s1
set_connection_parameter_value cpu.data_manager/ram.s1 baseAddress {0x00000000}
add_connection cpu.data_manager/cpu.dm_agent
set_connection_parameter_value cpu.data_manager/cpu.dm_agent baseAddress {0x00080000}
add_connection cpu.data_manager/cpu.timer_sw_agent
set_connection_parameter_value cpu.data_manager/cpu.timer_sw_agent baseAddress {0x00090000}
add_connection cpu.data_manager/jtag_uart.avalon_jtag_slave
set_connection_parameter_value cpu.data_manager/jtag_uart.avalon_jtag_slave baseAddress {0x00090078}
add_connection cpu.data_manager/software_led.s1
set_connection_parameter_value cpu.data_manager/software_led.s1 baseAddress {0x00091200}
add_connection cpu.data_manager/staging_spi.spi_control_port
set_connection_parameter_value cpu.data_manager/staging_spi.spi_control_port baseAddress {0x00091300}
add_connection cpu.data_manager/liteeth.bus
set_connection_parameter_value cpu.data_manager/liteeth.bus baseAddress {0x00100000}
add_connection cpu.data_manager/ru.avl_csr
set_connection_parameter_value cpu.data_manager/ru.avl_csr baseAddress {0x00091000}
add_connection cpu.data_manager/asmi_bridge.avs
set_connection_parameter_value cpu.data_manager/asmi_bridge.avs baseAddress {0x00091100}

add_connection cpu.platform_irq_rx/jtag_uart.irq
add_connection cpu.platform_irq_rx/liteeth.irq

# One connection per conduit interface; they pair by signal role.
add_connection asmi_bridge.asmi_addr/asmi.addr
add_connection asmi_bridge.asmi_read/asmi.read
add_connection asmi_bridge.asmi_rden/asmi.rden
add_connection asmi_bridge.asmi_write/asmi.write
add_connection asmi_bridge.asmi_datain/asmi.datain
add_connection asmi_bridge.asmi_shift_bytes/asmi.shift_bytes
add_connection asmi_bridge.asmi_sector_erase/asmi.sector_erase
add_connection asmi_bridge.asmi_wren/asmi.wren
add_connection asmi_bridge.asmi_read_rdid/asmi.read_rdid
add_connection asmi_bridge.asmi_read_status/asmi.read_status
add_connection asmi_bridge.asmi_dataout/asmi.dataout
add_connection asmi_bridge.asmi_busy/asmi.busy
add_connection asmi_bridge.asmi_data_valid/asmi.data_valid
add_connection asmi_bridge.asmi_status_out/asmi.status_out
add_connection asmi_bridge.asmi_illegal_write/asmi.illegal_write
add_connection asmi_bridge.asmi_illegal_erase/asmi.illegal_erase
add_connection asmi_bridge.asmi_rdid_out/asmi.rdid_out

add_connection clock_in.out_clk/asmi.clkin
add_connection reset_in.out_reset/asmi.reset
add_connection clock_in.out_clk/ruc.clock
add_connection reset_in.out_reset/ruc.reset

add_connection ru.read_param/ruc.read_param
add_connection ru.param/ruc.param
add_connection ru.reconfig/ruc.reconfig
add_connection ru.reset_timer/ruc.reset_timer
add_connection ruc.busy/ru.busy
add_connection ruc.data_out/ru.data_out
add_connection ru.write_param/ruc.write_param
add_connection ru.data_in/ruc.data_in
# Required on this family: the composed vendor IP wires it for Cyclone IV and
# Cyclone 10 LP and for nothing else.
add_connection ru.read_source/ruc.read_source


add_interface clk clock sink
set_interface_property clk EXPORT_OF clock_in.in_clk
add_interface reset reset sink
set_interface_property reset EXPORT_OF reset_in.in_reset
add_interface software_led conduit end
set_interface_property software_led EXPORT_OF software_led.external_connection
add_interface staging_spi conduit end
set_interface_property staging_spi EXPORT_OF staging_spi.external
add_interface ethernet conduit end
set_interface_property ethernet EXPORT_OF liteeth.mii

save_system {updater_sys.qsys}
