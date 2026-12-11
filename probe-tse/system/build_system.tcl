# Licence probe. The smallest system that instantiates Triple-Speed Ethernet,
# built only to find out what the tools do with an unlicensed IP: refuse, warn,
# or emit a time-limited bitstream. Nothing here is meant to run.
#
# Parameters match the configuration in the vendor RefKit demo, which is a
# working TSE instance for this board.
package require -exact qsys 16.0

create_system probe_tse
set_project_property DEVICE_FAMILY {Cyclone 10 LP}
set_project_property DEVICE {10CL055YU484C8G}

add_instance clk clock_source
set_instance_parameter_value clk {clockFrequency} {25000000}

add_instance tse altera_eth_tse
set_instance_parameter_value tse {core_variation} {SMALL_MAC_10_100}
set_instance_parameter_value tse {ifGMII} {MII}
set_instance_parameter_value tse {useMDIO} {true}
set_instance_parameter_value tse {enable_use_internal_fifo} {true}
set_instance_parameter_value tse {enable_shift16} {true}
set_instance_parameter_value tse {enable_hd_logic} {true}
set_instance_parameter_value tse {transceiver_type} {NONE}

# Every clock tied to the one source. Functionally wrong — the MII clocks come
# from the PHY — but this build exists to see the licence check, not to run.
add_connection clk.clk tse.control_port_clock_connection
add_connection clk.clk tse.pcs_mac_rx_clock_connection
add_connection clk.clk tse.pcs_mac_tx_clock_connection
add_connection clk.clk tse.receive_clock_connection
add_connection clk.clk tse.transmit_clock_connection
add_connection clk.clk_reset tse.reset_connection

add_interface clk clock sink
set_interface_property clk EXPORT_OF clk.clk_in
add_interface reset reset sink
set_interface_property reset EXPORT_OF clk.clk_in_reset

# The MII and MDIO conduits are exported so the MAC reaches real pins. Without
# them nothing drives the TSE and the fitter is free to strip it, which would
# make this probe answer a question about an empty design.
add_interface mii conduit end
set_interface_property mii EXPORT_OF tse.mac_mii_connection
add_interface mdio conduit end
set_interface_property mdio EXPORT_OF tse.mac_mdio_connection

save_system {probe_tse.qsys}
