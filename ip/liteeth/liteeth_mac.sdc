create_clock -name eth_rx_clk -period 40.0 [get_nets {eth_rx_clk}]
create_clock -name eth_tx_clk -period 40.0 [get_nets {eth_tx_clk}]
derive_pll_clocks -use_net_name
set_false_path -from [get_clocks {sys_clk}] -to [get_clocks {eth_rx_clk}]
set_false_path -from [get_clocks {sys_clk}] -to [get_clocks {eth_tx_clk}]
set_false_path -from [get_clocks {eth_rx_clk}] -to [get_clocks {eth_tx_clk}]