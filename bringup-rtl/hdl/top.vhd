-- TEI0009 smoke test: clock, pins and configuration, with no processor and no
-- reset input in the way.
--
--   led(3 downto 0)   driven high, always
--   led(7 downto 4)   driven low,  always
--   led(12 downto 8)  toggled from a counter off CLK25M
--
-- Whichever polarity the LEDs are wired in, one static group must light. A lit
-- static group with nothing blinking means the pins are fine and the clock is
-- not; nothing lit at all means the fault is upstream of this design.
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity top is
    port (
        clk : in  std_logic;
        led : out std_logic_vector(12 downto 0)
    );
end entity top;

architecture rtl of top is

    signal count : unsigned(24 downto 0) := (others => '0');

begin

    counter : process (clk)
    begin
        if rising_edge(clk) then
            count <= count + 1;
        end if;
    end process counter;

    led(3 downto 0)  <= (others => '1');
    led(7 downto 4)  <= (others => '0');
    -- Bit 23 of a 25 MHz count toggles every ~0.34 s.
    led(12 downto 8) <= (others => count(23));

end architecture rtl;
