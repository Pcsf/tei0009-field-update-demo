-- Wrapper for the Triple-Speed Ethernet licence probe. It exists so the MAC's
-- MII and MDIO reach top-level pins and cannot be optimised away; no pin
-- locations are given because nothing here is meant to meet a board.
library ieee;
use ieee.std_logic_1164.all;

entity top is
    port (
        clk       : in  std_logic;
        rst_n     : in  std_logic;
        mdc       : out std_logic;
        mdio_in   : in  std_logic;
        mdio_out  : out std_logic;
        mdio_oen  : out std_logic;
        rx_d      : in  std_logic_vector(3 downto 0);
        rx_dv     : in  std_logic;
        rx_err    : in  std_logic;
        tx_d      : out std_logic_vector(3 downto 0);
        tx_en     : out std_logic;
        tx_err    : out std_logic;
        crs       : in  std_logic;
        col       : in  std_logic
    );
end entity top;

architecture rtl of top is

    component probe_tse is
        port (
            clk_clk        : in  std_logic;
            mdio_mdc       : out std_logic;
            mdio_mdio_in   : in  std_logic;
            mdio_mdio_out  : out std_logic;
            mdio_mdio_oen  : out std_logic;
            mii_mii_rx_d   : in  std_logic_vector(3 downto 0);
            mii_mii_rx_dv  : in  std_logic;
            mii_mii_rx_err : in  std_logic;
            mii_mii_tx_d   : out std_logic_vector(3 downto 0);
            mii_mii_tx_en  : out std_logic;
            mii_mii_tx_err : out std_logic;
            mii_mii_crs    : in  std_logic;
            mii_mii_col    : in  std_logic;
            reset_reset_n  : in  std_logic
        );
    end component probe_tse;

begin

    u_tse : probe_tse
        port map (
            clk_clk        => clk,
            mdio_mdc       => mdc,
            mdio_mdio_in   => mdio_in,
            mdio_mdio_out  => mdio_out,
            mdio_mdio_oen  => mdio_oen,
            mii_mii_rx_d   => rx_d,
            mii_mii_rx_dv  => rx_dv,
            mii_mii_rx_err => rx_err,
            mii_mii_tx_d   => tx_d,
            mii_mii_tx_en  => tx_en,
            mii_mii_tx_err => tx_err,
            mii_mii_crs    => crs,
            mii_mii_col    => col,
            reset_reset_n  => rst_n
        );

end architecture rtl;
