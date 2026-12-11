# 25 MHz reference oscillator, per the frequency the vendor RefKit demo's
# Platform Designer clock source is configured for.
create_clock -name clk -period 40.000 [get_ports clk]
derive_clock_uncertainty

# rst_n and the LEDs are asynchronous to everything.
set_false_path -from [get_ports rst_n]
set_false_path -to   [get_ports led[*]]
