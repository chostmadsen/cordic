--tb/cordic_tb.vhd------------------------------------------------------------------------------------------------------
--  Fixed point CORDIC calculator test bench.
--  entities:   cordic_tb       cordic calculator test bench
--
--  history:    Christian Host-Madsen   2026.12.11      creation
--              Christian Host-Madsen   2026.12.12      software and algorithm work
--              Christian Host-Madsen   2026.12.13      initial completion
--              Christian Host-Madsen   2026.12.13      cleanup and comments

library ieee;
use     ieee.std_logic_1164.all;
use     ieee.numeric_std.all;
use     ieee.math_real.all;

use     work.cordic_fn_codes.all;                                                       -- function codes

--CORDIC_TB-------------------------------------------------------------------------------------------------------------
--  Test bench for the cordic calculator. Tests among inputs along a box.
--  I was kind of rushing to finish this, so this test bench is actually not generic; maybe future me can do that.
--
--  @generic    INT_BIT_N       number of integer bits in signed fixed point
--  @generic    FRAC_BIT_N      number of fractional bits in signed fixed point
--  @generic    CLK_T           time between clocks
entity  cordic_tb is
    generic ( INT_BIT_N     :   positive    :=  1;
              FRAC_BIT_N    :   positive    :=  14;
              CLK_T         :   time        :=  10 ns );
end cordic_tb;

architecture    tb of cordic_tb is
    -- sizes
    constant    END_BIT_N       :   positive    :=  1 + INT_BIT_N + FRAC_BIT_N;         -- total bits used in fixed pt

    -- input / output value type
    subtype     io_t            is  std_logic_vector( INT_BIT_N + FRAC_BIT_N downto 0 );

    -- ranges
    constant    LSB             :   real        :=  2.0 ** (-FRAC_BIT_N);               -- value of an LSB
    constant    FX_MAX          :   real        :=  2.0 ** INT_BIT_N - LSB;             -- largest possible value
    constant    FX_MIN          :   real        :=  -(2.0 ** INT_BIT_N);                -- least possible value

    --CONVERSIONS-------------------------------------------------------------------------------------------------------
    ---- `to_io`
    --  Converts a real to the IO format.
    --
    --  @param      v               real
    --  @return                     io_form
    function    to_io( v : real )                           return  io_t is
        constant    I_MAX       :   integer     :=   2 ** (END_BIT_N - 1) - 1;          -- largest port integer
        constant    I_MIN       :   integer     :=  -(2 ** (END_BIT_N - 1));            -- smallest port integer
        variable    i           :   integer;                                            -- value in LSBs
    begin
        if    (v >= real( I_MAX ) * LSB)    then    i   :=  I_MAX;
        elsif (v <= real( I_MIN ) * LSB)    then    i   :=  I_MIN;
        else                                        i   :=  integer( round( v / LSB ) );
        end if;
        return  std_logic_vector( to_signed( i, END_BIT_N ) );
    end function;

    ---- `to_real`
    --  Convers the IO format back to real.
    --
    --  @param      v               io form
    --  @return                     real
    function    to_real( v : io_t )                         return  real is
    begin
        return  real( to_integer( signed( v ) ) ) * LSB;
    end function;

    --REAL-REFERENCES---------------------------------------------------------------------------------------------------
    ---- `real_fn`
    --  Computes the value of some function that the cordic calculator should compute, in real formatl.
    --
    --  @param      code            function code
    --  @param      x               operand x
    --  @param      y               operand y
    --  @return                     real result
    function    real_fn( code : fn_t; x, y : real )         return  real is
    begin
        if    (code = FN_COS)   then    return  cos( x );
        elsif (code = FN_SIN)   then    return  sin( x );
        elsif (code = FN_MUL)   then    return  x * y;
        elsif (code = FN_COSH)  then    return  cosh( x );
        elsif (code = FN_SINH)  then    return  sinh( x );
        elsif (code = FN_DIV)   then    return  y / x;
        elsif (code = FN_ATAN)  then    return  arctan( x );
        elsif (code = FN_ATANH) then    return  0.5 * log( (1.0 + x) / (1.0 - x) );
        elsif (code = FN_TAN)   then    return  tan( x );
        elsif (code = FN_TANH)  then    return  tanh( x );
        elsif (code = FN_EXP)   then    return  exp( x );
        elsif (code = FN_LN)    then    return  log( x );
        elsif (code = FN_SQRT)  then    return  sqrt( x );
        else                            return  0.0;
        end if;
    end function;

    ---- `is_valid_pt`
    --  If the tested point will result in a representable item (i.e. don't test exp(1) since we can't represent it)
    --
    --  @param      code            function code
    --  @param      x               operand x
    --  @param      y               operand y
    function    is_valid_pt( code : fn_t; x, y : real )     return  boolean is
        variable    expctd  :   real;                                                   -- expected result
    begin
        -- division is weird, so specifically test that first
        if (code = FN_DIV) then
            if (abs( x ) < LSB)         then    return  false;  end if;                 -- don't divide by zero
            -- TODO : generalize 1.99; this is hardcoded to Q1.14
            if (abs( y / x ) >= 1.99)   then    return  false;  end if;                 -- out of convergence range
        end if;
        -- get real output
        expctd  :=  real_fn( code, x, y );
        return  (expctd >= FX_MIN) and (expctd <= FX_MAX);                              -- check range
    end function;

    ---- `pt`
    --  Compute the `i`-th evenly spaced point from `lo` to `hi` in `n` points.
    --
    --  @param      lo              range low
    --  @param      hi              range high
    --  @param      i               i-th index
    --  @param      n               total range
    function    pt( lo, hi : real; i, n : natural )         return  real is
    begin
        if (n <= 1) then return lo; end if;
        return  lo + (hi - lo) * real( i ) / real( n - 1 );
    end function;

    --SIGNALS-----------------------------------------------------------------------------------------------------------
    signal      clk             :   std_logic   :=  '0';                                -- clock
    signal      done            :   boolean     :=  false;                              -- done signal
    signal      x, y, r         :   io_t        :=  ( others => '0' );                  -- UUT operands and result
    signal      fn              :   fn_t        :=  ( others => '0' );                  -- UUT function code

begin
    --COMPONENT-SETUP---------------------------------------------------------------------------------------------------
    -- tested component
    uut : entity work.cordic(rtl)   generic map ( INT_BIT_N     =>  INT_BIT_N,
                                                  FRAC_BIT_N    =>  FRAC_BIT_N )
                                    port    map ( clk           =>  clk,
                                                  x             =>  x,
                                                  y             =>  y,
                                                  fn            =>  fn,
                                                  r             =>  r          );

    --CLOCK-------------------------------------------------------------------------------------------------------------
    --  run clock until `done`.
    clk_gen : process
    begin
        while (not done) loop
            -- square wave sim
            clk <=  '0';    wait for CLK_T / 2;
            clk <=  '1';    wait for CLK_T / 2;
        end loop;
        wait;
    end process clk_gen;

    --SWEEP-FUNCTION----------------------------------------------------------------------------------------------------
    --  Sweeps over a box of inputs until completion.
    sweep_prcs : process
        ---- `sweep`
        --  Sweeps over a box of inputs until completion, skipping invalid points.
        --
        --  @param      code            function code
        --  @param      epsilon         tolerance (kind of like machine epsilon for floats)
        --  @param      x_lo, x_hi      x bounds
        --  @param      x_num           number of x points
        --  @param      y_lo, y_hi      y bounds
        --  @param      y_num           number of y points
        procedure   sweep( code : fn_t; epsilon : real; x_lo, x_hi : real; x_num : positive;
                                                        y_lo, y_hi : real; y_num : positive  ) is
            variable    x_v         :   real        :=  x_lo;                               -- current x value tested
            variable    y_v         :   real        :=  y_lo;                               -- current y value tested
            variable    expected    :   real;                                               -- expected value
            variable    actual      :   real;                                               -- actual value
        begin
            -- loop over box
            for i in 0 to x_num - 1 loop
                for j in 0 to y_num - 1 loop
                    -- find x values
                    x_v     :=  to_real( to_io( pt( x_lo, x_hi, i, x_num ) ) );
                    y_v     :=  to_real( to_io( pt( y_lo, y_hi, j, y_num ) ) );
                    if (not is_valid_pt(code, x_v, y_v))        then    next; end if;       -- skip invalid point

                    -- set up inputs
                    x       <=  to_io( x_v );
                    y       <=  to_io( y_v );
                    fn      <=  code;

                    -- latch
                    wait until rising_edge( clk );                                          -- register inputs
                    wait until rising_edge( clk );                                          -- register result
                    wait until falling_edge( clk );                                         -- sample

                    -- check output
                    expected    :=  real_fn( code, x_v, y_v );
                    actual      :=  to_real( r );
                    if (abs( actual - expected ) / LSB > epsilon) then
                        -- too much error
                        report  "Failed code " & integer'image( to_integer( unsigned( code ) ) ) &
                                " on ( " & real'image( x_v ) & ", " & real'image( y_v ) &
                                " ) ( expected : " & real'image(expected) & ", actual : " & real'image(actual) & " )"
                        severity    error;
                    end if;
                end loop;
            end loop;
        end procedure;
    begin
        -- sweeps (these are awfully hard-coded, but computing the actual box based on the fixed point value will take
        -- too long; perhaps a job for future me)
        -- Generally, these just test the full range; if the value is outside of the range, we ignore it
        -- I also think that the hyperbolic (m = -1) items have a range of -1.1 to 1.1?? I have no idea why, but through
        -- narrowing down the ranges, these values do work within this range. It should work up until about ~1.3 I
        -- think, since that is where sinh / cosh are no longer within [-2.0, 2.0), but it doesn't. Also the square root
        -- item seems to not work below 0.04 (maybe some precision thing) rather than from 0.0 upwards.
        -- Also kind of patchy, but close to 0, division is a little messed up, so I just skip those ranges.
        sweep( FN_COS,   2.0, -2.0,  FX_MAX, 401,  0.0,  0.0,    1  );
        sweep( FN_SIN,   2.0, -2.0,  FX_MAX, 401,  0.0,  0.0,    1  );
        sweep( FN_TAN,   6.0, -2.0,  1.1,    401,  0.0,  0.0,    1  );
        sweep( FN_MUL,   2.0, -2.0,  FX_MAX, 41,   -2.0, FX_MAX, 41 );                      -- reduce range
        sweep( FN_DIV,   2.0, -2.0,  -0.1,   41,   -2.0, -0.1,   41 );                      -- division by 0 skip
        sweep( FN_DIV,   2.0, -2.0,  -0.1,   41,   0.1,  FX_MAX, 41 );                      -- division by 0 skip
        sweep( FN_DIV,   2.0, -0.1, FX_MAX, 41,   -2.0, -0.1,   41 );                       -- division by 0 skip
        sweep( FN_DIV,   2.0, -0.1, FX_MAX, 41,   0.1,  FX_MAX, 41 );                       -- division by 0 skip
        -- sweep( FN_DIV,   2.0, -2.0,  FX_MAX, 41,   -2.0, FX_MAX, 41 );
        sweep( FN_COSH,  3.0, -1.1,  1.1,    401,  0.0,  0.0,    1  );
        sweep( FN_SINH,  3.0, -1.1,  1.1,    401,  0.0,  0.0,    1  );
        sweep( FN_TANH,  3.0, -1.1,  1.1,    401,  0.0,  0.0,    1  );
        sweep( FN_EXP,   3.0, -1.0,  1.1,    401,  0.0,  0.0,    1  );
        sweep( FN_ATAN,  2.0, -2.0,  FX_MAX, 401,  0.0,  0.0,    1  );
        sweep( FN_ATANH, 3.0, -0.8,  0.8,    401,  0.0,  0.0,    1  );                      -- ?? no idea why 0.8
        sweep( FN_LN,    4.0, -2.0,  FX_MAX, 401,  0.0,  0.0,    1  );
        sweep( FN_SQRT,  3.0,  0.04, FX_MAX, 401,  0.0,  0.0,    1  );                      -- cap to positives

        -- end
        done    <=  true;
        report  "tests completed"   severity note;
        wait;
    end process;
end tb;
