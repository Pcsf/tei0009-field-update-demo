# Platform Designer component for the committed LiteEth AXI-Lite MAC.
# The generated Verilog remains untouched; a VHDL wrapper gives Platform
# Designer the MAC's actual 256 KiB local span and handles the board PHY straps.
package require -exact qsys 16.0

set_module_property NAME         liteeth_mac_wrapper
set_module_property DISPLAY_NAME "LiteEth MII MAC"
set_module_property VERSION      1.0
set_module_property GROUP        "Ethernet"
set_module_property AUTHOR       "Pcsf"
set_module_property DESCRIPTION  "LiteEth MAC-only core, AXI-Lite slave, MII PHY"
set_module_property EDITABLE     false

add_fileset synth QUARTUS_SYNTH generate_synth
set_fileset_property synth TOP_LEVEL liteeth_mac_wrapper

proc generate_synth { name } {
    add_fileset_file liteeth_mac_wrapper.vhd VHDL PATH "../../rtl/liteeth_mac_wrapper.vhd" TOP_LEVEL_FILE
    add_fileset_file liteeth_mac.v VERILOG PATH "../../../ip/liteeth/liteeth_mac.v"
}

add_interface sys_clock clock sink
add_interface_port sys_clock sys_clock clk Input 1

add_interface sys_reset reset sink
set_interface_property sys_reset associatedClock sys_clock
set_interface_property sys_reset synchronousEdges DEASSERT
add_interface_port sys_reset sys_reset reset Input 1

add_interface bus axi4lite end
set_interface_property bus associatedClock sys_clock
set_interface_property bus associatedReset sys_reset
set_interface_property bus readAcceptanceCapability 1
set_interface_property bus writeAcceptanceCapability 1
set_interface_property bus combinedAcceptanceCapability 1
add_interface_port bus bus_awaddr  awaddr  Input  18
add_interface_port bus bus_awprot  awprot  Input  3
add_interface_port bus bus_awready awready Output 1
add_interface_port bus bus_awvalid awvalid Input  1
add_interface_port bus bus_wdata   wdata   Input  32
add_interface_port bus bus_wstrb   wstrb   Input  4
add_interface_port bus bus_wready  wready  Output 1
add_interface_port bus bus_wvalid  wvalid  Input  1
add_interface_port bus bus_bresp   bresp   Output 2
add_interface_port bus bus_bvalid  bvalid  Output 1
add_interface_port bus bus_bready  bready  Input  1
add_interface_port bus bus_araddr  araddr  Input  18
add_interface_port bus bus_arprot  arprot  Input  3
add_interface_port bus bus_arready arready Output 1
add_interface_port bus bus_arvalid arvalid Input  1
add_interface_port bus bus_rdata   rdata   Output 32
add_interface_port bus bus_rresp   rresp   Output 2
add_interface_port bus bus_rvalid  rvalid  Output 1
add_interface_port bus bus_rready  rready  Input  1

add_interface irq interrupt sender
set_interface_property irq associatedClock sys_clock
set_interface_property irq associatedReset sys_reset
set_interface_property irq associatedAddressablePoint bus
add_interface_port irq interrupt irq Output 1

# One exported conduit carries the physical MII and MDIO signals.  Receive-side
# ports are bidirectional because the wrapper drives the KSZ8081 strap values
# while reset is low, then releases them for normal PHY operation.
add_interface mii conduit end
add_interface_port mii mii_rx_clk  rx_clk  Bidir  1
add_interface_port mii mii_tx_clk  tx_clk  Input  1
add_interface_port mii mii_col     col     Bidir  1
add_interface_port mii mii_crs     crs     Bidir  1
add_interface_port mii mii_mdc     mdc     Output 1
add_interface_port mii mii_mdio    mdio    Bidir  1
add_interface_port mii mii_rst_n   rst_n   Output 1
add_interface_port mii mii_rx_data rx_data Bidir  4
add_interface_port mii mii_rx_dv   rx_dv   Bidir  1
add_interface_port mii mii_rx_er   rx_er   Bidir  1
add_interface_port mii mii_tx_data tx_data Output 4
add_interface_port mii mii_tx_en   tx_en   Output 1
add_interface_port mii mii_intr_n  intr_n  Bidir  1
