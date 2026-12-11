-- TEI0009 bring-up.
--
-- The system reset is generated on-chip rather than taken from the board's
-- RST_GPIO pin: a held external reset is indistinguishable from a dead
-- processor at the LEDs, and this design should not depend on a pin whose idle
-- level has not been established.
--
-- led(12) is driven here, not by the processor. It is the control: it blinks
-- whenever the clock runs and the bitstream loaded, so a still processor LED
-- can only mean the software.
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

    -- Platform Designer emits Verilog; the component is declared here so the
    -- VHDL side has a matching interface.
    component nios_bringup is
        port (
            clk_clk       : in  std_logic;
            reset_reset_n : in  std_logic;
            led_export    : out std_logic_vector(12 downto 0)
        );
    end component nios_bringup;

    -- Registers power up to their declared value at configuration, so this
    -- releases reset a fixed number of clocks after the device starts.
    signal por       : std_logic_vector(15 downto 0) := (others => '0');
    signal heartbeat : unsigned(24 downto 0)         := (others => '0');
    signal cpu_led   : std_logic_vector(12 downto 0);

begin

    reset_release : process (clk)
    begin
        if rising_edge(clk) then
            if por(15) = '0' then
                por <= por(14 downto 0) & '1';
            end if;
        end if;
    end process reset_release;

    heartbeat_counter : process (clk)
    begin
        if rising_edge(clk) then
            heartbeat <= heartbeat + 1;
        end if;
    end process heartbeat_counter;

    u_sys : nios_bringup
        port map (
            clk_clk       => clk,
            reset_reset_n => por(15),
            led_export    => cpu_led
        );

    led(11 downto 0) <= cpu_led(11 downto 0);
    led(12)          <= heartbeat(23);

end architecture rtl;
