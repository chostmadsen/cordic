--inc/cordic_fn_codes.vhd-----------------------------------------------------------------------------------------------
--  CORDIC function codes.
--  entities:   cordic_fn_codes cordic function holder
--
--  history:    Christian Host-Madsen   2026.12.11      creation
--              Christian Host-Madsen   2026.12.12      software and algorithm work
--              Christian Host-Madsen   2026.12.13      initial completion
--              Christian Host-Madsen   2026.12.13      cleanup and comments

library ieee;
use     ieee.std_logic_1164.all;

--CORDIC_FN_CODES-------------------------------------------------------------------------------------------------------
--  Function code definition for the CORDIC calculator.
--
--  @constant   FN_BIT_N        number of bits encoding fns
--  @subtype    fn_t            function code holder type
--  @constant   FN_COS..FN_SQRT function codes (see actual package for these)
package cordic_fn_codes is
    -- function declarations
    constant    FN_BIT_N    :   positive    :=  5;                                      -- number of bits encoding fns
    subtype     fn_t        is  std_logic_vector( FN_BIT_N - 1 downto 0 );              -- function code holder type

    -- function codes (inputs x, y).
    constant    FN_COS      :   fn_t        := "00001";                                 -- cos(x)
    constant    FN_SIN      :   fn_t        := "00101";                                 -- sin(x)
    constant    FN_MUL      :   fn_t        := "00100";                                 -- x * y
    constant    FN_COSH     :   fn_t        := "00010";                                 -- cosh(x)
    constant    FN_SINH     :   fn_t        := "00110";                                 -- sinh(x)
    constant    FN_DIV      :   fn_t        := "01100";                                 -- y / x
    constant    FN_ATAN     :   fn_t        := "01101";                                 -- arctan(x)
    constant    FN_ATANH    :   fn_t        := "01110";                                 -- arctanh(x)
    constant    FN_TAN      :   fn_t        := "10001";                                 -- tan(x)
    constant    FN_TANH     :   fn_t        := "10010";                                 -- tanh(x)
    constant    FN_EXP      :   fn_t        := "10110";                                 -- exp(x)
    constant    FN_LN       :   fn_t        := "11110";                                 -- ln(x)
    constant    FN_SQRT     :   fn_t        := "11010";                                 -- sqrt(x)
end package;
