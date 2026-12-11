-- Testbench for the ASMI Avalon wrapper.
--
-- The wrapper is the only path from software to the configuration device, so
-- the case that matters most is the one where it must do NOTHING: a write or
-- erase aimed outside the writable window has to be stopped here, before the IP
-- ever sees a strobe.
--
-- The flash model enforces the IP's own enable conditions, read out of the
-- generated netlist: the page buffer loads only while wren is high, write and
-- sector_erase are sampled only while wren is high, and a write with an empty
-- page buffer raises illegal_write instead of programming. A strobe that
-- reaches the IP at the wrong moment therefore does nothing here too, which is
-- the only way this bench can speak about the allowed path at all.
library ieee;
use ieee.std_logic_1164.all;
use ieee.numeric_std.all;

entity asmi_avalon_tb is
end entity asmi_avalon_tb;

architecture sim of asmi_avalon_tb is

    constant CLK_PERIOD : time    := 20 ns;
    constant FLOOR_ADDR : natural := 16#100000#;
    constant CEIL_ADDR  : natural := 16#200000#;

    -- The model covers a slice of the window rather than the whole device.
    constant MODEL_BASE : natural := FLOOR_ADDR;
    constant MODEL_SIZE : natural := 1024;
    constant PAGE_SIZE  : natural := 256;

    signal clk   : std_logic := '0';
    signal reset : std_logic := '1';

    signal avs_address   : std_logic_vector(2 downto 0)  := (others => '0');
    signal avs_read      : std_logic                     := '0';
    signal avs_write     : std_logic                     := '0';
    signal avs_writedata : std_logic_vector(31 downto 0) := (others => '0');
    signal avs_readdata  : std_logic_vector(31 downto 0);

    signal asmi_addr         : std_logic_vector(23 downto 0);
    signal asmi_read         : std_logic;
    signal asmi_rden         : std_logic;
    signal asmi_write        : std_logic;
    signal asmi_datain       : std_logic_vector(7 downto 0);
    signal asmi_shift_bytes  : std_logic;
    signal asmi_sector_erase : std_logic;
    signal asmi_wren         : std_logic;
    signal asmi_read_rdid    : std_logic;
    signal asmi_read_status  : std_logic;

    signal asmi_dataout       : std_logic_vector(7 downto 0) := (others => '0');
    signal asmi_busy          : std_logic := '0';
    signal asmi_data_valid    : std_logic := '0';
    signal asmi_status_out    : std_logic_vector(7 downto 0) := (others => '0');
    signal asmi_illegal_write : std_logic := '0';
    signal asmi_illegal_erase : std_logic := '0';
    signal asmi_rdid_out      : std_logic_vector(7 downto 0) := (others => '0');

    type mem_t is array (0 to MODEL_SIZE - 1) of std_logic_vector(7 downto 0);
    signal mem : mem_t := (others => x"FF");

    type page_t is array (0 to PAGE_SIZE - 1) of std_logic_vector(7 downto 0);
    signal pgbuf     : page_t := (others => x"FF");
    signal pgbuf_cnt : natural := 0;

    signal rd_ptr  : natural := 0;
    signal reading : boolean := false;

    -- The engine clocks a byte out over SPI, so bytes arrive tens of cycles
    -- apart rather than one per cycle.
    constant BYTE_GAP : natural := 4;
    signal gap_cnt : natural := 0;

    -- What the model actually did, as opposed to what it was asked to do.
    signal prog_bytes : natural := 0;
    signal erases     : natural := 0;

    constant RDID_VALUE : std_logic_vector(7 downto 0) := x"15";

    constant REG_CTRL   : std_logic_vector(2 downto 0) := "000";
    constant REG_ADDR   : std_logic_vector(2 downto 0) := "001";
    constant REG_STATUS : std_logic_vector(2 downto 0) := "010";
    constant REG_DATA   : std_logic_vector(2 downto 0) := "011";
    constant REG_RDID   : std_logic_vector(2 downto 0) := "100";

    constant CMD_READ     : natural := 0;
    constant CMD_WREN     : natural := 1;
    constant CMD_WRITE    : natural := 2;
    constant CMD_ERASE    : natural := 3;
    constant CMD_RDID     : natural := 4;
    constant CMD_CLR_REF  : natural := 6;
    constant CMD_WREN_CLR : natural := 7;

    constant ST_READY    : natural := 1;
    constant ST_REFUSED  : natural := 4;
    constant ST_WREN     : natural := 5;

    signal failures : natural := 0;
    -- Readback is combinational on the address, so it is sampled during the
    -- read cycle rather than after it.
    signal rd_data  : std_logic_vector(31 downto 0) := (others => '0');

    function in_model (a : natural) return boolean is
    begin
        return a >= MODEL_BASE and a < MODEL_BASE + MODEL_SIZE;
    end function in_model;

begin

    clk <= not clk after CLK_PERIOD / 2;

    dut : entity work.asmi_avalon
        generic map (
            WRITE_FLOOR => FLOOR_ADDR,
            WRITE_CEIL  => CEIL_ADDR
        )
        port map (
            clk => clk, reset => reset,
            avs_address => avs_address, avs_read => avs_read,
            avs_write => avs_write, avs_writedata => avs_writedata,
            avs_readdata => avs_readdata,
            asmi_addr => asmi_addr, asmi_read => asmi_read,
            asmi_rden => asmi_rden, asmi_write => asmi_write,
            asmi_datain => asmi_datain, asmi_shift_bytes => asmi_shift_bytes,
            asmi_sector_erase => asmi_sector_erase, asmi_wren => asmi_wren,
            asmi_read_rdid => asmi_read_rdid, asmi_read_status => asmi_read_status,
            asmi_dataout => asmi_dataout, asmi_busy => asmi_busy,
            asmi_data_valid => asmi_data_valid, asmi_status_out => asmi_status_out,
            asmi_illegal_write => asmi_illegal_write,
            asmi_illegal_erase => asmi_illegal_erase,
            asmi_rdid_out => asmi_rdid_out
        );

    -- Stand-in for the ASMI engine and the device behind it. The enable
    -- conditions are the IP's, not this bench's invention:
    --   page buffer load : shift_bytes & wren & ~write
    --   write            : sampled while wren is high
    --   sector erase     : sampled while wren is high
    --   empty buffer     : write raises illegal_write and programs nothing
    flash_model : process (clk)
        variable a : natural;
    begin
        if rising_edge(clk) then
            asmi_illegal_write <= '0';

            if asmi_shift_bytes = '1' and asmi_wren = '1' and asmi_write = '0'
               and pgbuf_cnt < PAGE_SIZE then
                pgbuf(pgbuf_cnt) <= asmi_datain;
                pgbuf_cnt        <= pgbuf_cnt + 1;
            end if;

            if asmi_write = '1' and asmi_wren = '1' then
                if pgbuf_cnt = 0 then
                    asmi_illegal_write <= '1';
                else
                    for i in 0 to PAGE_SIZE - 1 loop
                        if i < pgbuf_cnt then
                            a := to_integer(unsigned(asmi_addr)) + i;
                            if in_model(a) then
                                -- Programming clears bits; it never sets them.
                                mem(a - MODEL_BASE) <= mem(a - MODEL_BASE) and pgbuf(i);
                            end if;
                        end if;
                    end loop;
                    prog_bytes <= prog_bytes + pgbuf_cnt;
                    pgbuf_cnt  <= 0;
                end if;
            end if;

            if asmi_sector_erase = '1' and asmi_wren = '1' then
                mem    <= (others => x"FF");
                erases <= erases + 1;
            end if;

            if asmi_read_rdid = '1' then
                asmi_rdid_out <= RDID_VALUE;
            end if;

            -- The engine samples `read` only while `rden` is high, streams a
            -- byte per cycle for as long as both stay high, and ends the read
            -- when `rden` falls.
            -- data_valid is a LEVEL: once a byte is out it stays asserted for
            -- the rest of the operation, and the operation ends when rden
            -- falls. It is not a per-byte pulse, and rden is not a stall.
            if asmi_read = '1' and asmi_rden = '1' then
                if not reading then
                    rd_ptr  <= to_integer(unsigned(asmi_addr));
                    reading <= true;
                    gap_cnt <= 0;
                elsif gap_cnt < BYTE_GAP then
                    gap_cnt <= gap_cnt + 1;
                else
                    asmi_dataout    <= mem(rd_ptr - MODEL_BASE) when in_model(rd_ptr)
                                       else x"FF";
                    asmi_data_valid <= '1';
                    rd_ptr          <= rd_ptr + 1;
                    gap_cnt         <= 0;
                end if;
            else
                reading         <= false;
                asmi_data_valid <= '0';
            end if;
        end if;
    end process flash_model;

    stimulus : process

        procedure tick (n : natural := 1) is
        begin
            for i in 1 to n loop
                wait until rising_edge(clk);
            end loop;
        end procedure tick;

        procedure avs_wr (a : std_logic_vector(2 downto 0); d : natural) is
        begin
            avs_address   <= a;
            avs_writedata <= std_logic_vector(to_unsigned(d, 32));
            avs_write     <= '1';
            tick;
            avs_write     <= '0';
            tick;
        end procedure avs_wr;

        procedure avs_rd (a : std_logic_vector(2 downto 0)) is
        begin
            avs_address <= a;
            avs_read    <= '1';
            wait for CLK_PERIOD / 4;
            rd_data     <= avs_readdata;
            tick;
            avs_read    <= '0';
            tick;
        end procedure avs_rd;

        -- Waiting on the flag rather than on a delay is the point of the
        -- flow control: the bench must not know how fast the engine is.
        procedure wait_ready is
            variable guard : natural := 0;
        begin
            loop
                avs_address <= REG_STATUS;
                avs_read    <= '1';
                wait for CLK_PERIOD / 4;
                exit when avs_readdata(ST_READY) = '1';
                wait until rising_edge(clk);
                guard := guard + 1;
                if guard > 400 then
                    report "FAIL: no byte ever became ready" severity error;
                    exit;
                end if;
            end loop;
            avs_read <= '0';
            wait until rising_edge(clk);
        end procedure wait_ready;

        procedure check (cond : boolean; what : string) is
        begin
            if not cond then
                report "FAIL: " & what severity error;
                failures <= failures + 1;
            else
                report "pass: " & what severity note;
            end if;
        end procedure check;

    begin
        tick(4);
        reset <= '0';
        tick(4);

        -- ── The guard: nothing outside the window may reach the device ──────

        -- The golden image sits below the window.
        avs_wr(REG_CTRL, 2 ** CMD_WREN);
        avs_wr(REG_ADDR, 16#000000#);
        avs_wr(REG_CTRL, 2 ** CMD_WRITE);
        tick(2);
        check(prog_bytes = 0, "write at 0x000000 programs nothing");
        avs_rd(REG_STATUS);
        check(rd_data(ST_REFUSED) = '1', "refusal is reported in status");

        avs_wr(REG_ADDR, 16#0F0000#);
        avs_wr(REG_CTRL, 2 ** CMD_ERASE);
        tick(2);
        check(erases = 0, "erase below the window erases nothing");

        -- The ceiling is the first byte beyond the window.
        avs_wr(REG_ADDR, CEIL_ADDR);
        avs_wr(REG_CTRL, 2 ** CMD_WRITE);
        tick(2);
        check(prog_bytes = 0, "write at the ceiling programs nothing");

        avs_wr(REG_CTRL, 2 ** CMD_WREN_CLR);
        avs_wr(REG_CTRL, 2 ** CMD_CLR_REF);

        -- ── Write enable is a level, not an event ──────────────────────────

        avs_rd(REG_STATUS);
        check(rd_data(ST_WREN) = '0', "write enable is clear after being cleared");

        avs_wr(REG_CTRL, 2 ** CMD_WREN);
        avs_rd(REG_STATUS);
        check(rd_data(ST_WREN) = '1', "write enable stays set across bus cycles");

        -- ── The allowed path: an erase and a write that must take effect ───

        avs_wr(REG_ADDR, MODEL_BASE);
        avs_wr(REG_CTRL, 2 ** CMD_ERASE);
        tick(2);
        check(erases = 1, "erase inside the window reaches the device");

        -- Three bytes into the page buffer, then the write.
        avs_wr(REG_ADDR, MODEL_BASE);
        avs_wr(REG_DATA, 16#DE#);
        avs_wr(REG_DATA, 16#AD#);
        avs_wr(REG_DATA, 16#01#);
        avs_wr(REG_CTRL, 2 ** CMD_WRITE);
        tick(2);
        check(prog_bytes = 3, "write inside the window programs the bytes it was given");
        check(mem(0) = x"DE" and mem(1) = x"AD" and mem(2) = x"01",
              "the programmed bytes are the bytes that were shifted in");

        -- ── Reading back what was written ──────────────────────────────────

        avs_wr(REG_ADDR, MODEL_BASE);

        avs_wr(REG_CTRL, 2 ** CMD_READ);
        wait_ready;
        avs_rd(REG_STATUS);
        check(rd_data(ST_READY) = '1', "a byte is announced as ready");
        avs_rd(REG_DATA);
        check(rd_data(7 downto 0) = x"DE", "read returns the addressed byte");

        avs_wr(REG_CTRL, 2 ** CMD_READ);
        wait_ready;
        avs_rd(REG_DATA);
        check(rd_data(7 downto 0) = x"AD", "the address advances by itself");

        avs_wr(REG_CTRL, 2 ** CMD_READ);
        wait_ready;
        avs_rd(REG_DATA);
        check(rd_data(7 downto 0) = x"01", "and keeps advancing");

        -- Re-addressing mid-run must be honoured, not ignored.
        avs_wr(REG_ADDR, MODEL_BASE);
        avs_wr(REG_CTRL, 2 ** CMD_READ);
        wait_ready;
        avs_rd(REG_DATA);
        check(rd_data(7 downto 0) = x"DE", "a new address is honoured");

        -- ── A write with no write enable must do nothing ───────────────────

        avs_wr(REG_CTRL, 2 ** CMD_WREN_CLR);
        avs_wr(REG_ADDR, MODEL_BASE + 16);
        avs_wr(REG_DATA, 16#5A#);
        avs_wr(REG_CTRL, 2 ** CMD_WRITE);
        tick(2);
        check(prog_bytes = 3, "a write without write enable programs nothing");
        check(mem(16) = x"FF", "the byte behind an unenabled write is untouched");

        -- ── The rest of the register file ──────────────────────────────────

        avs_wr(REG_CTRL, 2 ** CMD_RDID);
        tick(3);
        avs_rd(REG_RDID);
        check(rd_data(7 downto 0) = RDID_VALUE, "the device id reads back");

        avs_wr(REG_ADDR, 16#123456#);
        avs_rd(REG_ADDR);
        check(rd_data(23 downto 0) = x"123456", "address register holds its value");

        tick(4);
        if failures = 0 then
            report "ALL TESTS PASSED" severity note;
        else
            report "TESTS FAILED: " & integer'image(failures) severity failure;
        end if;
        std.env.stop;
    end process stimulus;

end architecture sim;
