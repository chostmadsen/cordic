--inc/cordic_hlpr_fns.vhd-----------------------------------------------------------------------------------------------
--  CORDIC helper functions.
--  entities:   cordic_hlpr_fns cordic helper functions
--
--  history:    Christian Host-Madsen   2026.12.11      creation
--              Christian Host-Madsen   2026.12.12      software and algorithm work
--              Christian Host-Madsen   2026.12.13      initial completion
--              Christian Host-Madsen   2026.12.13      cleanup and comments

library ieee;
use     ieee.std_logic_1164.all;
use     ieee.numeric_std.all;

--CORDIC_HLPR_FNS-------------------------------------------------------------------------------------------------------
--  General helper functions for the CORDIC calculator.
--
--  @fn         ceil_lg         computes ceil(lg(n))
--  @fn         max             max of two numbers
--  @fn         add_sub         adder / subtractor
package cordic_hlpr_fns is
    ---- `ceil_lg`
    --  Computs ceil(lg(n)).
    --
    --  @param      n               number to ceil(lg(n)); positive
    --  @return                     ceil(lg(n)).
    function    ceil_lg( n : positive )                     return  natural;

    ---- `max`
    --  Finds the maximum of two integers. On equality, returns b.
    --
    --  @param      a               number a
    --  @param      b               number b
    --  @return                     max of a and b
    function    max( a, b : integer )                       return  integer;

    ---- `add_sub`
    --  Adder / subtractor for two signed values, and the sub flag. Drop-in replacement anywhere, so it can be any sort
    --  of adder / subtractor, but currently, it is just a ripple carry adder.
    --
    --  @param      a               number a
    --  @param      b               number b
    --  @param      sub             whether to do subtraction
    --  @return                     a + b or a - b
    function    add_sub( a, b : signed; sub : boolean )     return  signed;
end package;

package body    cordic_hlpr_fns is
    ---- `ceil_lg`
    function    ceil_lg( n : positive )                     return  natural is
        variable    rslt    :   natural     :=  0;          -- eventual result accumulator
        variable    pwr     :   positive    :=  1;          -- current 2^rslt
    begin
        while (pwr < n) loop
            pwr     :=  pwr * 2;                            -- pwr << 1 (2^rslt)
            rslt    :=  rslt + 1;                           -- increment result
        end loop;
        return  rslt;
    end function;

    ---- `max`
    function    max( a, b : integer )                       return  integer is
    begin
        if (a > b) then return a; else return b; end if;    --  (a > b) ? a : b;
    end function;

    ---- `add_sub`
    function    add_sub( a, b : signed; sub : boolean )     return  signed is
        constant    N       :   natural     :=  a'length;   -- size
        variable    aa      :   std_logic_vector( N - 1 downto 0 );             -- a as std logic
        variable    bb      :   std_logic_vector( N - 1 downto 0 );             -- b (or not b for sub) as std logic
        variable    c       :   std_logic;                                      -- carry in
        variable    s       :   std_logic_vector( N - 1 downto 0 );             -- sum bits
    begin
        -- check length
        assert (a'length = b'length)    report  "adder / subtractor bit mismatch"   severity failure;

        -- conversion
        aa      :=  std_logic_vector( a );
        if (sub) then                                       -- subtracting
            bb  :=  not std_logic_vector( b );
            c   :=  '1';
        else                                                -- adding
            bb  :=  std_logic_vector( b );
            c   :=  '0';
        end if;

        -- ripple carry adder
        for i in 0 to N - 2 loop
            s( i )  :=  aa( i ) xor bb( i ) xor c;
            c       :=  (aa( i ) and bb( i )) or (c and (aa( i ) xor bb( i )));
        end loop;
        -- final bit
        s( N - 1 )  :=  aa( N - 1 ) xor bb( N - 1 ) xor c;

        -- return sum
        return  signed( s );
    end function;
end package body;
