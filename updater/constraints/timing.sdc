# This is the only constraint file the build reads (project.mk: QUARTUS_SDC).
# ip/liteeth/liteeth_mac.sdc is generator output, not a second constraint file:
# it names internal nets as though the MAC were the top level and is never
# sourced.  It is kept because it is the only thing that changes when the MAC is
# regenerated, which is why the build hashes it -- see scripts/check_sdc_drift.sh.
#
# 25 MHz, measured on this board during bring-up: a counter bit predicted 1.49
# blinks per second and 1.5 was observed.
create_clock -name clk -period 40.000 [get_ports clk]

# The KSZ8081 supplies independent 25 MHz MII receive and transmit clocks.
# LiteEth crosses all three domains through its generated asynchronous FIFOs
# and synchronizers.  Its generated SDC names internal nets as though the MAC
# were the project top level; constrain the physical integration ports here.
create_clock -name eth_rx_clk -period 40.000 [get_ports eth_rx_clk]
create_clock -name eth_tx_clk -period 40.000 [get_ports eth_tx_clk]
# Grouped rather than false-pathed pairwise: set_false_path between clocks is
# directional, and the three statements this replaces cut only one direction
# each, leaving the receive- and transmit-to-system crossings analysed as though
# they were synchronous.  The generated liteeth_mac.sdc has the same gap.
set_clock_groups -asynchronous \
    -group {clk} \
    -group {eth_rx_clk} \
    -group {eth_tx_clk}

# KSZ8081MNX/RNB data-sheet MII timing at 100BASE-TX: receive outputs appear
# 16..25 ns after RXC rises; transmit inputs require 10 ns setup and 0 ns hold
# at TXC.  The PHY launches receive data on one edge and LiteEth captures it on
# the next.  Board trace delay is negligible beside these data-sheet limits.
set_input_delay  -clock eth_rx_clk -min 16.000 [get_ports {eth_rx_data[*] eth_rx_dv}]
set_input_delay  -clock eth_rx_clk -max 25.000 [get_ports {eth_rx_data[*] eth_rx_dv}]
set_output_delay -clock eth_tx_clk -min  0.000 [get_ports {eth_tx_data[*] eth_tx_en}]
set_output_delay -clock eth_tx_clk -max 10.000 [get_ports {eth_tx_data[*] eth_tx_en}]

# The staging flash runs mode-0 SPI at only 6.25 MHz. Its controller produces
# SCLK and samples MISO synchronously, while the board pins form a source-
# synchronous peripheral interface rather than a system-clock I/O contract.
# Device timing is validated at the pins on hardware; keep it out of the 25 MHz
# system-clock interface analysis.
set_false_path -from [get_ports f_io1]
set_false_path -to [get_ports {f_cs f_clk f_io0 f_io2 f_io3}]

# MDIO is software-bit-banged and the remaining bidirectional MII pins are
# driven only as static PHY straps while reset is asserted.  They have no
# synchronous external timing contract.  Configuration and JTAG pins belong to
# hardened blocks whose timing is outside the user design.
set_false_path -from [get_ports {clk eth_mdio altera_reserved_tdi altera_reserved_tms *ALTERA_DATA0}]
set_false_path -to [get_ports {led[*] eth_mdc eth_mdio eth_rst_n eth_col eth_crs eth_intr_n \
                               eth_rx_data[*] eth_rx_dv eth_rx_er \
                               altera_reserved_tdo *ALTERA_DCLK *ALTERA_SCE *ALTERA_SDO}]

derive_clock_uncertainty
