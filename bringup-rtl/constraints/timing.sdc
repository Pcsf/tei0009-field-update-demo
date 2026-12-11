# CLK25M, 25 MHz.
create_clock -name clk -period 40.000 [get_ports clk]
derive_clock_uncertainty
set_false_path -to [get_ports led[*]]
