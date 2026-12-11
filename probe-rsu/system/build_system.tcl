# Remote-update probe: can a Nios V drive the remote update controller on this
# device, and does Quartus Lite emit a programming file for it?
#
# The design is not wired to do anything useful. It exists to answer the licence
# question on the tools before the flash map is designed around the IP — the
# lesson from Triple-Speed Ethernet and from Nios V/m itself.
package require -exact qsys 16.0

create_system probe_rsu
set_project_property DEVICE_FAMILY {Cyclone 10 LP}
set_project_property DEVICE {10CL055YU484C8G}

add_instance clock_in altera_clock_bridge
set_instance_parameter_value clock_in EXPLICIT_CLOCK_RATE {50000000.0}

add_instance reset_in altera_reset_bridge
set_instance_parameter_value reset_in SYNCHRONOUS_EDGES {none}

add_instance cpu intel_niosv_m
set_instance_parameter_value cpu enableDebug {1}
set_instance_parameter_value cpu numGpr {32}
set_instance_parameter_value cpu resetSlave {ram.s1}
set_instance_parameter_value cpu resetOffset {0}

add_instance ram altera_avalon_onchip_memory2
set_instance_parameter_value ram memorySize {32768}
set_instance_parameter_value ram initMemContent {1}
set_instance_parameter_value ram useNonDefaultInitFile {1}
set_instance_parameter_value ram initializationFileName {probe_rsu_ram.hex}

add_instance jtag_uart altera_avalon_jtag_uart

add_instance ru altera_avalon_remote_update_controller
set_instance_parameter_value ru DEVICE_FAMILY {Cyclone 10 LP}
set_instance_parameter_value ru is_epcq {1}

add_connection clock_in.out_clk/cpu.clk
add_connection clock_in.out_clk/ram.clk1
add_connection clock_in.out_clk/jtag_uart.clk
add_connection clock_in.out_clk/ru.clk

add_connection reset_in.out_reset/cpu.reset
add_connection reset_in.out_reset/ram.reset1
add_connection reset_in.out_reset/jtag_uart.reset
add_connection reset_in.out_reset/ru.reset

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
add_connection cpu.data_manager/ru.avl_csr
set_connection_parameter_value cpu.data_manager/ru.avl_csr baseAddress {0x00091000}

add_connection cpu.platform_irq_rx/jtag_uart.irq

add_interface clk clock sink
set_interface_property clk EXPORT_OF clock_in.in_clk
add_interface reset reset sink
set_interface_property reset EXPORT_OF reset_in.in_reset

save_system {probe_rsu.qsys}
