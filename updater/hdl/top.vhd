-- Field-update design, top level.
--
-- The active-serial pins are owned by the ASMI IP, which instantiates the
-- device's ASMI block itself, so they never reach this level. This level keeps
-- the independent RTL heartbeat outside the processor subsystem.
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity top is
    port (
        clk : in std_logic;
        led : out std_logic_vector(12 downto 0);

        f_cs  : out std_logic;
        f_clk : out std_logic;
        f_io0 : out std_logic;
        f_io1 : in  std_logic;
        f_io2 : out std_logic;
        f_io3 : out std_logic;

        eth_rx_clk  : inout std_logic;
        eth_tx_clk  : in    std_logic;
        eth_col     : inout std_logic;
        eth_crs     : inout std_logic;
        eth_mdc     : out   std_logic;
        eth_mdio    : inout std_logic;
        eth_rst_n   : out   std_logic;
        eth_rx_data : inout std_logic_vector(3 downto 0);
        eth_rx_dv   : inout std_logic;
        eth_rx_er   : inout std_logic;
        eth_tx_data : out   std_logic_vector(3 downto 0);
        eth_tx_en   : out   std_logic;
        eth_intr_n  : inout std_logic
    );
end entity top;

architecture rtl of top is

    component updater_sys is
        port (
            clk_clk          : in    std_logic;
            ethernet_rx_clk  : inout std_logic;
            ethernet_tx_clk  : in    std_logic;
            ethernet_col     : inout std_logic;
            ethernet_crs     : inout std_logic;
            ethernet_mdc     : out   std_logic;
            ethernet_mdio    : inout std_logic;
            ethernet_rst_n   : out   std_logic;
            ethernet_rx_data : inout std_logic_vector(3 downto 0);
            ethernet_rx_dv   : inout std_logic;
            ethernet_rx_er   : inout std_logic;
            ethernet_tx_data : out   std_logic_vector(3 downto 0);
            ethernet_tx_en    : out   std_logic;
            ethernet_intr_n   : inout std_logic;
            reset_reset        : in  std_logic;
            software_led_export : out std_logic_vector(11 downto 0);
            staging_spi_MISO   : in  std_logic;
            staging_spi_MOSI   : out std_logic;
            staging_spi_SCLK   : out std_logic;
            staging_spi_SS_n   : out std_logic
        );
    end component updater_sys;

    signal por           : std_logic_vector(15 downto 0) := (others => '0');
    signal rtl_heartbeat : unsigned(24 downto 0)         := (others => '0');
    signal software_led  : std_logic_vector(11 downto 0);

begin

    reset_release : process (clk)
    begin
        if rising_edge(clk) then
            if por(15) = '0' then
                por <= por(14 downto 0) & '1';
            end if;
        end if;
    end process reset_release;

    -- Independent control heartbeat. At 25 MHz, bit 23 gives a 1.49 Hz full
    -- blink cycle and continues even when the CPU or JTAG UART stalls.
    rtl_heartbeat_counter : process (clk)
    begin
        if rising_edge(clk) then
            rtl_heartbeat <= rtl_heartbeat + 1;
        end if;
    end process rtl_heartbeat_counter;

    led(11 downto 0) <= software_led;
    led(12)          <= rtl_heartbeat(23);

    -- Standard-SPI mode uses IO0 as MOSI and IO1 as MISO. The active-low
    -- write-protect and hold/reset functions must remain inactive.
    f_io2 <= '1';
    f_io3 <= '1';

    u_sys : updater_sys
        port map (
            clk_clk          => clk,
            ethernet_rx_clk  => eth_rx_clk,
            ethernet_tx_clk  => eth_tx_clk,
            ethernet_col     => eth_col,
            ethernet_crs     => eth_crs,
            ethernet_mdc     => eth_mdc,
            ethernet_mdio    => eth_mdio,
            ethernet_rst_n   => eth_rst_n,
            ethernet_rx_data => eth_rx_data,
            ethernet_rx_dv   => eth_rx_dv,
            ethernet_rx_er   => eth_rx_er,
            ethernet_tx_data => eth_tx_data,
            ethernet_tx_en    => eth_tx_en,
            ethernet_intr_n   => eth_intr_n,
            reset_reset        => not por(15),
            software_led_export => software_led,
            staging_spi_MISO   => f_io1,
            staging_spi_MOSI   => f_io0,
            staging_spi_SCLK   => f_clk,
            staging_spi_SS_n   => f_cs
        );

end architecture rtl;
