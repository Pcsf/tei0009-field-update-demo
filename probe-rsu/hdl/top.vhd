-- Remote-update probe top level. Nothing is exported beyond the clock: the
-- probe answers a licence question, not a functional one.
library ieee;
use ieee.std_logic_1164.all;

entity top is
    port (
        clk : in std_logic
    );
end entity top;

architecture rtl of top is

    component probe_rsu is
        port (
            clk_clk     : in std_logic;
            reset_reset : in std_logic
        );
    end component probe_rsu;

    signal por : std_logic_vector(15 downto 0) := (others => '0');

begin

    reset_release : process (clk)
    begin
        if rising_edge(clk) then
            if por(15) = '0' then
                por <= por(14 downto 0) & '1';
            end if;
        end if;
    end process reset_release;

    u_sys : probe_rsu
        port map (
            clk_clk     => clk,
            reset_reset => not por(15)
        );

end architecture rtl;
