-- Platform Designer wrapper around the generated LiteEth MAC.
--
-- The generated core has a 32-bit AXI-Lite address port but only decodes a
-- 256 KiB local map.  This wrapper exposes that local width to Platform
-- Designer and zero-extends it for the core, so the interconnect can relocate
-- the MAC without changing the generated Verilog.
--
-- The KSZ8081 MII receive pins are also its reset-time strap pins.  The board
-- has no complete passive strap network, so they are driven to the RefKit's
-- known-good settings while reset is asserted and released afterwards.
library ieee;
use ieee.std_logic_1164.all;

entity liteeth_mac_wrapper is
    port (
        sys_clock : in  std_logic;
        sys_reset : in  std_logic;

        bus_araddr  : in  std_logic_vector(17 downto 0);
        bus_arprot  : in  std_logic_vector(2 downto 0);
        bus_arready : out std_logic;
        bus_arvalid : in  std_logic;
        bus_awaddr  : in  std_logic_vector(17 downto 0);
        bus_awprot  : in  std_logic_vector(2 downto 0);
        bus_awready : out std_logic;
        bus_awvalid : in  std_logic;
        bus_bready  : in  std_logic;
        bus_bresp   : out std_logic_vector(1 downto 0);
        bus_bvalid  : out std_logic;
        bus_rdata   : out std_logic_vector(31 downto 0);
        bus_rready  : in  std_logic;
        bus_rresp   : out std_logic_vector(1 downto 0);
        bus_rvalid  : out std_logic;
        bus_wdata   : in  std_logic_vector(31 downto 0);
        bus_wready  : out std_logic;
        bus_wstrb   : in  std_logic_vector(3 downto 0);
        bus_wvalid  : in  std_logic;

        interrupt : out std_logic;

        mii_rx_clk  : inout std_logic;
        mii_tx_clk  : in    std_logic;
        mii_col     : inout std_logic;
        mii_crs     : inout std_logic;
        mii_mdc     : out   std_logic;
        mii_mdio    : inout std_logic;
        mii_rst_n   : out   std_logic;
        mii_rx_data : inout std_logic_vector(3 downto 0);
        mii_rx_dv   : inout std_logic;
        mii_rx_er   : inout std_logic;
        mii_tx_data : out   std_logic_vector(3 downto 0);
        mii_tx_en   : out   std_logic;
        mii_intr_n  : inout std_logic
    );
end entity liteeth_mac_wrapper;

architecture rtl of liteeth_mac_wrapper is

    component liteeth_mac is
        port (
            bus_araddr   : in  std_logic_vector(31 downto 0);
            bus_arprot   : in  std_logic_vector(2 downto 0);
            bus_arready  : out std_logic;
            bus_arvalid  : in  std_logic;
            bus_awaddr   : in  std_logic_vector(31 downto 0);
            bus_awprot   : in  std_logic_vector(2 downto 0);
            bus_awready  : out std_logic;
            bus_awvalid  : in  std_logic;
            bus_bready   : in  std_logic;
            bus_bresp    : out std_logic_vector(1 downto 0);
            bus_bvalid   : out std_logic;
            bus_rdata    : out std_logic_vector(31 downto 0);
            bus_rready   : in  std_logic;
            bus_rresp    : out std_logic_vector(1 downto 0);
            bus_rvalid   : out std_logic;
            bus_wdata    : in  std_logic_vector(31 downto 0);
            bus_wready   : out std_logic;
            bus_wstrb    : in  std_logic_vector(3 downto 0);
            bus_wvalid   : in  std_logic;
            interrupt    : out std_logic;
            mii_clocks_rx : in std_logic;
            mii_clocks_tx : in std_logic;
            mii_col      : in  std_logic;
            mii_crs      : in  std_logic;
            mii_mdc      : out std_logic;
            mii_mdio     : inout std_logic;
            mii_rst_n    : out std_logic;
            mii_rx_data  : in  std_logic_vector(3 downto 0);
            mii_rx_dv    : in  std_logic;
            mii_rx_er    : in  std_logic;
            mii_tx_data  : out std_logic_vector(3 downto 0);
            mii_tx_en    : out std_logic;
            sys_clock    : in  std_logic;
            sys_reset    : in  std_logic
        );
    end component liteeth_mac;

    -- The RefKit holds reset for 100 ms.  At 25 MHz this is 2,500,000 clocks.
    constant PHY_RESET_CYCLES : natural := 2_500_000;
    signal reset_count        : natural range 0 to PHY_RESET_CYCLES := 0;
    signal phy_reset_n        : std_logic;
    signal mac_phy_reset_n    : std_logic;
    signal strap_drive        : std_logic := '1';

begin

    reset_delay : process (sys_clock)
    begin
        if rising_edge(sys_clock) then
            if sys_reset = '1' then
                reset_count <= 0;
            elsif reset_count < PHY_RESET_CYCLES then
                reset_count <= reset_count + 1;
            end if;
        end if;
    end process reset_delay;

    phy_reset_n <= '1' when reset_count = PHY_RESET_CYCLES and
                            mac_phy_reset_n = '1' else '0';
    mii_rst_n <= phy_reset_n;

    -- Keep the straps valid for one 25 MHz system clock after RST rises. The
    -- RefKit reference design does the same with a registered reset copy, so
    -- this provides a measured 40 ns hold time instead of releasing reset and
    -- the strap drivers in the same delta cycle.
    strap_hold : process (sys_clock)
    begin
        if rising_edge(sys_clock) then
            if phy_reset_n = '0' then
                strap_drive <= '1';
            else
                strap_drive <= '0';
            end if;
        end if;
    end process strap_hold;

    -- KSZ8081 straps: PHY address 0, full duplex, normal operation, MII mode,
    -- broadcast enabled and NAND-tree test disabled.  Once reset is released,
    -- every receive-side pin returns to high impedance and becomes a PHY output.
    mii_rx_data <= "0001" when strap_drive = '1' else (others => 'Z');
    mii_rx_dv   <= '0'    when strap_drive = '1' else 'Z';
    mii_rx_er   <= '0'    when strap_drive = '1' else 'Z';
    mii_col     <= '0'    when strap_drive = '1' else 'Z';
    mii_crs     <= '0'    when strap_drive = '1' else 'Z';
    mii_rx_clk  <= '0'    when strap_drive = '1' else 'Z';
    mii_intr_n  <= '0'    when strap_drive = '1' else 'Z';

    u_mac : liteeth_mac
        port map (
            bus_araddr    => (31 downto 18 => '0') & bus_araddr,
            bus_arprot    => bus_arprot,
            bus_arready   => bus_arready,
            bus_arvalid   => bus_arvalid,
            bus_awaddr    => (31 downto 18 => '0') & bus_awaddr,
            bus_awprot    => bus_awprot,
            bus_awready   => bus_awready,
            bus_awvalid   => bus_awvalid,
            bus_bready    => bus_bready,
            bus_bresp     => bus_bresp,
            bus_bvalid    => bus_bvalid,
            bus_rdata     => bus_rdata,
            bus_rready    => bus_rready,
            bus_rresp     => bus_rresp,
            bus_rvalid    => bus_rvalid,
            bus_wdata     => bus_wdata,
            bus_wready    => bus_wready,
            bus_wstrb     => bus_wstrb,
            bus_wvalid    => bus_wvalid,
            interrupt     => interrupt,
            mii_clocks_rx => mii_rx_clk,
            mii_clocks_tx => mii_tx_clk,
            mii_col       => mii_col,
            mii_crs       => mii_crs,
            mii_mdc       => mii_mdc,
            mii_mdio      => mii_mdio,
            mii_rst_n     => mac_phy_reset_n,
            mii_rx_data   => mii_rx_data,
            mii_rx_dv     => mii_rx_dv,
            mii_rx_er     => mii_rx_er,
            mii_tx_data   => mii_tx_data,
            mii_tx_en     => mii_tx_en,
            sys_clock     => sys_clock,
            sys_reset     => sys_reset
        );

end architecture rtl;
