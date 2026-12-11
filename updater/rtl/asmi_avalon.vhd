-- Avalon-MM front end to the ASMI Parallel IP.
--
-- ASMI Parallel is the only path from fabric to the active-serial configuration
-- device on this family, and it presents one conduit per signal rather than a
-- bus interface, so it cannot attach to an interconnect unaided.
--
-- Every field write to the configuration device passes through here, which is
-- why the write guard lives here and not at the call sites: one chokepoint is
-- checkable, five are not.
--
-- The guard bounds are generics, not registers. A software-writable guard is
-- not a guard.
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity asmi_avalon is
    generic (
        -- Writable window, in flash byte addresses: [FLOOR, CEIL).
        -- Anything outside is refused, including the golden image.
        WRITE_FLOOR : natural := 16#100000#;
        WRITE_CEIL  : natural := 16#200000#
    );
    port (
        clk   : in std_logic;
        reset : in std_logic;

        -- Avalon-MM slave, 32-bit, word-addressed
        avs_address   : in  std_logic_vector(2 downto 0);
        avs_read      : in  std_logic;
        avs_write     : in  std_logic;
        avs_writedata : in  std_logic_vector(31 downto 0);
        avs_readdata  : out std_logic_vector(31 downto 0);

        -- ASMI Parallel conduits
        asmi_addr         : out std_logic_vector(23 downto 0);
        asmi_read         : out std_logic;
        asmi_rden         : out std_logic;
        asmi_write        : out std_logic;
        asmi_datain       : out std_logic_vector(7 downto 0);
        asmi_shift_bytes  : out std_logic;
        asmi_sector_erase : out std_logic;
        asmi_wren         : out std_logic;
        asmi_read_rdid    : out std_logic;
        asmi_read_status  : out std_logic;
        asmi_dataout      : in  std_logic_vector(7 downto 0);
        asmi_busy         : in  std_logic;
        asmi_data_valid   : in  std_logic;
        asmi_status_out   : in  std_logic_vector(7 downto 0);
        asmi_illegal_write: in  std_logic;
        asmi_illegal_erase: in  std_logic;
        asmi_rdid_out     : in  std_logic_vector(7 downto 0)
    );
end entity asmi_avalon;

architecture rtl of asmi_avalon is

    constant REG_CTRL   : std_logic_vector(2 downto 0) := "000";
    constant REG_ADDR   : std_logic_vector(2 downto 0) := "001";
    constant REG_STATUS : std_logic_vector(2 downto 0) := "010";
    constant REG_DATA   : std_logic_vector(2 downto 0) := "011";
    constant REG_RDID   : std_logic_vector(2 downto 0) := "100";

    -- CTRL is write-one-to-issue; the bits are commands, not state.
    constant CMD_READ    : natural := 0;
    constant CMD_WREN    : natural := 1;
    constant CMD_WRITE   : natural := 2;
    constant CMD_ERASE   : natural := 3;
    constant CMD_RDID    : natural := 4;
    constant CMD_STATUS  : natural := 5;
    -- A refusal is sticky and cleared only by an explicit command. Clearing it
    -- on a status read would mean two readers race for it, and this is the bit
    -- that says the design refused to touch the configuration device.
    constant CMD_CLR_REF : natural := 6;
    -- Write enable is a level the IP samples, so it needs an explicit release.
    constant CMD_WREN_CLR : natural := 7;

    signal addr_reg  : unsigned(23 downto 0) := (others => '0');
    signal data_reg  : std_logic_vector(7 downto 0) := (others => '0');
    signal refused   : std_logic := '0';

    -- The IP gates the page buffer, the write and the erase on wren being high
    -- at the moment each is sampled, so this is a level held across bus cycles
    -- rather than a strobe. Pulsed for one cycle, as the other commands are,
    -- it enables nothing and every write silently does nothing.
    signal wren_lvl  : std_logic := '0';

    -- Every register write acts once, on the cycle the transaction begins,
    -- rather than for as long as the interconnect holds `write` high.
    signal wr_d       : std_logic := '0';
    signal wr_stb     : std_logic;

    -- One byte per read operation, because the IP offers no way to do better
    -- from software. Its continuous read cannot be paused: `data_valid` is a
    -- level held for the whole operation rather than a pulse per byte, and
    -- dropping `rden` to stall the engine ENDS the read instead of pausing it.
    -- A consumer that cannot take a byte every few cycles therefore takes one
    -- byte and stops. The address advances on its own so a caller reads a run
    -- of bytes without re-addressing between them.
    type rd_state_t is (RD_IDLE, RD_SETTLE, RD_FETCH, RD_DRAIN);
    signal rd_state   : rd_state_t := RD_IDLE;
    signal byte_reg   : std_logic_vector(7 downto 0) := (others => '0');
    signal byte_ready : std_logic := '0';

    -- A command that would write or erase outside the window is refused here
    -- and never reaches the IP, so the device cannot be touched by it at all.
    function in_window (a : unsigned) return boolean is
    begin
        return to_integer(a) >= WRITE_FLOOR and to_integer(a) < WRITE_CEIL;
    end function in_window;

begin

    asmi_addr   <= std_logic_vector(addr_reg);
    asmi_datain <= data_reg;
    asmi_wren   <= wren_lvl;
    -- `read` is only ever sampled on a cycle where `rden` is high, so the two
    -- rise together.
    asmi_read   <= '1' when rd_state = RD_FETCH else '0';
    asmi_rden   <= '1' when rd_state = RD_FETCH else '0';
    wr_stb      <= avs_write and not wr_d;

    regs : process (clk)
    begin
        if rising_edge(clk) then
            if reset = '1' then
                addr_reg          <= (others => '0');
                data_reg          <= (others => '0');
                refused           <= '0';
                wren_lvl          <= '0';
                rd_state          <= RD_IDLE;
                byte_ready        <= '0';
                byte_reg          <= (others => '0');
                wr_d              <= '0';
                asmi_write        <= '0';
                asmi_shift_bytes  <= '0';
                asmi_sector_erase <= '0';
                asmi_read_rdid    <= '0';
                asmi_read_status  <= '0';
            else
                -- Command strobes are single-cycle; write enable is not.
                asmi_write        <= '0';
                asmi_shift_bytes  <= '0';
                asmi_sector_erase <= '0';
                asmi_read_rdid    <= '0';
                asmi_read_status  <= '0';
                wr_d              <= avs_write;

                if wr_stb = '1' then
                    case avs_address is
                        when REG_ADDR =>
                            addr_reg <= unsigned(avs_writedata(23 downto 0));

                        when REG_DATA =>
                            data_reg         <= avs_writedata(7 downto 0);
                            asmi_shift_bytes <= '1';

                        when REG_CTRL =>
                            if avs_writedata(CMD_READ) = '1' and rd_state = RD_IDLE then
                                byte_ready <= '0';
                                rd_state   <= RD_SETTLE;
                            end if;
                            if avs_writedata(CMD_RDID) = '1' then
                                asmi_read_rdid <= '1';
                            end if;
                            if avs_writedata(CMD_STATUS) = '1' then
                                asmi_read_status <= '1';
                            end if;
                            if avs_writedata(CMD_WREN) = '1' then
                                wren_lvl <= '1';
                            end if;
                            if avs_writedata(CMD_WREN_CLR) = '1' then
                                wren_lvl <= '0';
                            end if;
                            if avs_writedata(CMD_CLR_REF) = '1' then
                                refused <= '0';
                            end if;

                            -- The two destructive commands, and the only place
                            -- the window is consulted.
                            if avs_writedata(CMD_WRITE) = '1' then
                                if in_window(addr_reg) then
                                    asmi_write <= '1';
                                else
                                    refused <= '1';
                                end if;
                            end if;
                            if avs_writedata(CMD_ERASE) = '1' then
                                if in_window(addr_reg) then
                                    asmi_sector_erase <= '1';
                                else
                                    refused <= '1';
                                end if;
                            end if;

                        when others =>
                            null;
                    end case;
                end if;

                case rd_state is
                    when RD_IDLE =>
                        null;

                    -- A previous operation's data_valid has to fall before a
                    -- new one starts, or its level is taken as this one's byte.
                    when RD_SETTLE =>
                        if asmi_data_valid = '0' then
                            rd_state <= RD_FETCH;
                        end if;

                    when RD_FETCH =>
                        if asmi_data_valid = '1' then
                            byte_reg   <= asmi_dataout;
                            byte_ready <= '1';
                            addr_reg   <= addr_reg + 1;
                            rd_state   <= RD_DRAIN;
                        end if;

                    when RD_DRAIN =>
                        if asmi_data_valid = '0' then
                            rd_state <= RD_IDLE;
                        end if;
                end case;
            end if;
        end if;
    end process regs;

    readback : process (avs_address, asmi_dataout, asmi_busy, asmi_data_valid,
                        asmi_illegal_write, asmi_illegal_erase, asmi_status_out,
                        asmi_rdid_out, addr_reg, refused, wren_lvl, rd_state,
                        byte_reg, byte_ready)
    begin
        avs_readdata <= (others => '0');
        case avs_address is
            when REG_ADDR =>
                avs_readdata(23 downto 0) <= std_logic_vector(addr_reg);
            when REG_DATA =>
                avs_readdata(7 downto 0) <= byte_reg;
            when REG_RDID =>
                avs_readdata(7 downto 0) <= asmi_rdid_out;
            when REG_STATUS =>
                avs_readdata(0) <= asmi_busy;
                avs_readdata(1) <= byte_ready;
                avs_readdata(2) <= asmi_illegal_write;
                avs_readdata(3) <= asmi_illegal_erase;
                avs_readdata(4) <= refused;
                avs_readdata(5) <= wren_lvl;
                if rd_state /= RD_IDLE then
                    avs_readdata(6) <= '1';
                end if;
                avs_readdata(15 downto 8) <= asmi_status_out;
            when others =>
                null;
        end case;
    end process readback;

end architecture rtl;
