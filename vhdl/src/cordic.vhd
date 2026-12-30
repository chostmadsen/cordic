--src/cordic.vhd--------------------------------------------------------------------------------------------------------
--  Fixed point CORDIC calculator.
--  Info from https://web.cs.ucla.edu/digital_arithmetic/files/ch11.pdf (has extra stuff, like hyperbolic convergence,
--  and has initial vector values).
--  entities:   cordic          cordic calculator
--
--  history:    Christian Host-Madsen   2026.12.11      creation
--              Christian Host-Madsen   2026.12.12      software and algorithm work
--              Christian Host-Madsen   2026.12.13      initial completion
--              Christian Host-Madsen   2026.12.13      cleanup and comments

library ieee;
use     ieee.std_logic_1164.all;
use     ieee.numeric_std.all;
use     ieee.math_real.all;                                 -- praying the synthesizer won't implode over this

use     work.cordic_fn_codes.all;                                                       -- function codes
use     work.cordic_hlpr_fns.all;                                                       -- helper functions

--CORDIC----------------------------------------------------------------------------------------------------------------
--  CORDIC calculator supporting sine, cosine, and tangent; multiplication and division; hyperbolic sine, cosine, and
--  tangent; normal and hyperbolic arctangent; and exponentiation, natural logarithm, and square rooting. Represents
--  inputs and outputs in Q[INT_BIT_N].[FRAC_BIT_N] format. Angles are in radians for trigonometric functions. Some
--  operations will over / underflow for the full range; for example, exp(1) will overflow from ~2.718 to ~-1.282.
--
--  This is a lot to read, so you can largely ignore everything for the ROM values, as these can be calculated
--  externally too.
--
--  @generic    INT_BIT_N       number of integer bits in signed fixed point
--  @generic    FRAC_BIT_N      number of fractional bits in signed fixed point
--  @in         clk             clock (rising edge detects)
--  @in         x               calculator operand x input
--  @in         y               calculator operand y input
--  @in         fn              function code (see `inc/cordic_fn_codes.vhd for the decoding of these)
--  @out        r               result of operation (latched next clock rising edge after inputs)
entity  cordic is
    generic ( INT_BIT_N     :   positive    :=  1;
              FRAC_BIT_N    :   positive    :=  14 );
    port    ( clk           :   in  std_logic;
              x             :   in  std_logic_vector( INT_BIT_N + FRAC_BIT_N     downto 0 );
              y             :   in  std_logic_vector( INT_BIT_N + FRAC_BIT_N     downto 0 );
              fn            :   in  std_logic_vector( FN_BIT_N               - 1 downto 0 );
              r             :   out std_logic_vector( INT_BIT_N + FRAC_BIT_N     downto 0 )  );
end cordic;

--  RTL of `cordic`.
architecture    rtl of cordic is
    --ITERATION-NUMBER--------------------------------------------------------------------------------------------------
    ---- `hprblc_iter_n`
    --  Computes the number of iterations for the hyperbolic system; since the normal sequence (0, 1, 2, ...) doesn't
    --  converge, repeat a few (repeat_{k + 1} = 3 repeat_k + 1)
    --
    --  @param      n               number of fractional bits + 1 (largest shift amount)
    --  @return                     total number of iterations
    function    hprblc_iter_n( n : positive )               return  positive is
        variable    rptd_iter   :   positive    :=  4;      -- current repeated iteration
        variable    n_rpts      :   natural     :=  0;      -- number of repeats
    begin
        while (rptd_iter  <= n) loop
            n_rpts      :=  n_rpts + 1;                     -- one more repeat
            rptd_iter   :=  3 * rptd_iter + 1;              -- compute next repeated iteration
        end loop;
        return  n + n_rpts;
    end function;

    -- one past fractional bits for convergence, with the sequence starting at 0.
    constant    N_CRCLR         :   positive    :=  FRAC_BIT_N + 2;                     -- circular system iter num
    constant    N_LNR           :   positive    :=  FRAC_BIT_N + 2;                     -- linear system iter num
    -- with repeats, and with the sequence starting at 1.
    constant    N_HPRBLC        :   positive    :=  hprblc_iter_n(FRAC_BIT_N + 1);      -- hyperbolic system iter num

    constant    N_MAX           :   positive    :=  max(N_LNR, N_HPRBLC);               -- maximum iteration number

    --SIZING------------------------------------------------------------------------------------------------------------
    constant    END_BIT_N       :   positive    :=  1 + INT_BIT_N + FRAC_BIT_N;         -- total bits used in fixed pt

    -- number of extra bits to prevent over / underflow
    constant    MSB_BIT_N       :   positive    :=  2;                                  -- overflow prevention bits
    constant    LSB_BIT_N       :   natural     :=  ceil_lg(N_MAX);                     -- underflow prevention bits

    constant    INTRNL_BIT_N    :   positive    :=  MSB_BIT_N + END_BIT_N + LSB_BIT_N;  -- internal representation bits

    --TYPES-------------------------------------------------------------------------------------------------------------
    -- general types
    type        nat_arr         is  array ( natural range <> ) of natural;              -- natural array

    -- mode types
    type        mode_t          is  ( HPRBLC_T, LNR_T, CRCLR_T );                       -- mode types

    -- return types
    type        rtrn_t          is  ( ALPHA_T, BETA_T, GAMMA_T, SLL_GAMMA_T, NULL_T);   -- return type

    -- internal storage types
    subtype     word_t          is  signed( INTRNL_BIT_N - 1 downto 0 );                -- internal word type
    type        word_arr        is  array ( natural range <> ) of word_t;               -- word array

    -- vector types
    type        vec3_t          is  record      alpha       :   word_t;                 -- vector element alpha
                                                beta        :   word_t;                 -- vector element beta
                                                gamma       :   word_t;     end record; -- vector element gamma
    type        vec3_arr        is  array ( natural range <> ) of vec3_t;               -- vector 3 array

    -- control types
    type        ctrl_t          is  record      m           :   mode_t;                 -- mode
                                                rtrn        :   rtrn_t;                 -- return type
                                                repass      :   boolean;                -- multi-pass (needs division)
                                                vctr        :   boolean;    end record; -- vectoring / rotation mode
    type        ctrl_arr        is  array ( natural range <> ) of ctrl_t;               -- ctrl array
    type        ctrl_2_t        is  record      rtrn        :   rtrn_t;                 -- return type
                                                repass      :   boolean;    end record; -- multi-pass (dividing)
    type        ctrl_2_arr      is  array ( natural range <> ) of ctrl_2_t;             -- second pass ctrl array

    --ROM-VALUE-COMPUTATION-HELPER-FUNCTIONS----------------------------------------------------------------------------
    ---- `to_fixed`
    --  Converts floating point to fixed-point.
    --
    --  @param      flt             floating point to convert
    --  @return                     fixed-point format
    function    to_fixed    ( flt : real )                  return  word_t is
    begin
        return to_signed( integer( round( flt * 2.0 ** (FRAC_BIT_N + LSB_BIT_N) ) ), INTRNL_BIT_N );
    end function;

    --ROM-VALUE-COMPUTATION-SHIFT-SEQUENCES-----------------------------------------------------------------------------
    ---- `hprblc_shfts`
    --  Finds hyperbolic shift sequence (due to repeats and 1 indexing.); places the repeat values in to the array.
    --
    --  @return                     hyperbolic shift sequence
    function    hprblc_shfts                                return  nat_arr is
        variable    shfts   :   nat_arr( 0 to N_MAX - 1 ) := ( others => 0 );           -- shift sequence
        variable    shft_v  :   natural     :=  1;                                      -- current shift amount
        variable    rpt_val :   natural     :=  4;                                      -- next shift to repeat
        variable    i       :   natural     :=  0;                                      -- loop slot index
    begin
        while (i < N_HPRBLC) loop
            shfts( i )  :=  shft_v;
            i           :=  i + 1;                          -- increment
            if (shft_v = rpt_val and i < N_HPRBLC) then
                shfts( i )  :=  shft_v;                     -- additional shift to add in
                i           :=  i + 1;                      -- extra increment and next shift value recomp
                rpt_val     :=  3 * rpt_val + 1;
            end if;
            shft_v      :=  shft_v + 1;                     -- increment shift value
        end loop;
        return  shfts;                                      -- shifts found
    end function;

    --ROM-VALUE-COMPUTATION-ANGLES--------------------------------------------------------------------------------------
    ---- `crclr_angles`
    --  Circular angles for all iterations (k is the index in the array).
    --
    --  @return                     angles
    function    crclr_angles                                return  word_arr is
        variable    angles      :   word_arr( 0 to N_MAX - 1 )  :=  ( others => ( others => '0' ) );
    begin
        for k in 0 to N_CRCLR - 1 loop
            angles( k )     :=  to_fixed( arctan( 2.0 ** (-k) ) );
        end loop;
        return  angles;
    end function;

    ---- `lnr_angles`
    --  Linear angles for all iterations (k is the index in the array).
    --
    --  @return                     angles
    function    lnr_angles                                  return  word_arr is
        variable    angles      :   word_arr( 0 to N_MAX - 1 )  :=  ( others => ( others => '0' ) );
    begin
        for k in 0 to N_LNR - 1 loop
            angles( k )     :=  to_fixed( 2.0 ** (-k) );
        end loop;
        return  angles;
    end function;

    ---- `hprblc_angles`
    --  Hyperbolic angles for all iterations (k is the index in the array).
    --
    --  @return                     angles
    function    hprblc_angles                               return  word_arr is
        variable    angles      :   word_arr( 0 to N_MAX - 1 )  :=  ( others => ( others => '0' ) );
        constant    SHFT_H_tmp  :   nat_arr ( 0 to N_MAX - 1 )  :=  hprblc_shfts;   -- hyperbolic shift sequence
        variable    pwr_2       :   real;                                           -- 2^{-SHFT_H_tmp[ k ]}
    begin
        for k in 0 to N_HPRBLC - 1 loop
            pwr_2           :=  2.0 ** ( -SHFT_H_tmp( k ) );
            angles( k )     :=  to_fixed( 0.5 * log( (1.0 + pwr_2) / (1.0 - pwr_2) ) );
        end loop;
        return angles;
    end function;

    --ROM-VALUE-COMPUTATION-GAINS---------------------------------------------------------------------------------------
    ---- `crclr_gain`
    --  Computes the gain for circular modes. Takes it as we get to `N_CRCLR` iterations, the number of iterations for
    --  circular modes.
    --
    --  @return                     gain
    function    crclr_gain                                  return  real is
        variable    gain        :   real    :=  1.0;        -- running gain
    begin
        for k in 0 to N_CRCLR - 1 loop                      -- gain after `N_CRCLR` iterations
            gain            :=  gain / sqrt( 1.0 + 2.0 ** (-2 * k) );
        end loop;
        return  gain;
    end function;

    ---- `hprblc_gain`
    --  Computes the gain for hyperbolic modes. Takes it as we get to `N_HPRBLC` iterations, the number of iterations
    --  for hyperbolic modes.
    --
    --  @return                     gain
    function    hprblc_gain                                 return  real is
        variable    gain        :   real    :=  1.0;        -- running gain
        constant    SHFT_H_tmp  :   nat_arr ( 0 to N_MAX - 1 )  :=  hprblc_shfts;       -- hyperbolic shift sequence
    begin
        for k in 0 to N_HPRBLC - 1 loop                     -- gain after `N_HPRBLC` iterations
            gain            :=  gain / sqrt( 1.0 - 2.0 ** (-2 * SHFT_H_tmp( k )) );
        end loop;
        return  gain;
    end function;

    --ROM-VALUES--------------------------------------------------------------------------------------------------------
    -- shifts (all other shift sequences are just the sequence from 0 of natural numbers)
    constant    SHFT_H          :   nat_arr( 0 to N_MAX - 1 )   :=  hprblc_shfts;       -- hyperbolic shift sequence

    -- angle tables
    constant    ANGL_C          :   word_arr( 0 to N_MAX - 1 )  :=  crclr_angles;       -- circular
    constant    ANGL_L          :   word_arr( 0 to N_MAX - 1 )  :=  lnr_angles;         -- linear
    constant    ANGL_H          :   word_arr( 0 to N_MAX - 1 )  :=  hprblc_angles;      -- hyperbolic

    -- gains (linear gain is 1, K_L = 1)
    constant    K_C             :   word_t  :=  to_fixed(  crclr_gain );                -- circular, ~0.607253
    constant    K_C_NEG         :   word_t  :=  to_fixed( -crclr_gain );                -- circular, ~-0.607253
    constant    K_H             :   word_t  :=  to_fixed(  hprblc_gain );               -- hyperbolic, ~1.207497

    -- factor out the gain K_H so we don't need to multiply this back in later
    constant    C_SQRT          :   word_t  :=  to_fixed( hprblc_gain ** 2 / 4.0 );     -- square root constant

    --CORDIC-STAGE------------------------------------------------------------------------------------------------------

    ---- `cordic_stage`
    --  A singular stage of the CORDIC calculation. Can be skipped for the second pass (for tan / tanh).
    --
    --  @param      w               vector input
    --  @param      k               stage index
    --  @param      m               mode (circular, linear, hyperbolic)
    --  @param      vctr_m          whether to use vectoring mode
    --  @param      en              whether to enable stage (zeros otherwise)
    function    cordic_stage( w : vec3_t; k : natural; m : mode_t; vctr_m : boolean; en : boolean )
                return  vec3_t is
        variable    do_stage    :   boolean;                -- whether to do stage
        variable    beta_adj    :   word_t;                 -- adjustment of component beta
        variable    alpha_adj   :   word_t;                 -- adjustment of component alpha
        variable    gamma_adj   :   word_t;                 -- adjustment of component gamma
        variable    sigma_k     :   boolean;                -- sigma_k is whether we add or subtract
        variable    alpha_sub   :   boolean;                -- whether to add or subtract alpha
    begin
        -- determine adjustments to alpha, beta, and gamma
        case m is   when    CRCLR_T     =>  beta_adj    :=  shift_right( w.alpha, k );
                                            alpha_adj   :=  shift_right( w.beta,  k );
                                            gamma_adj   :=  ANGL_C( k );
                                            do_stage    :=  k < N_CRCLR;
                    when    LNR_T       =>  beta_adj    :=  shift_right( w.alpha, k );
                                            alpha_adj   :=  to_fixed( 0.0 );
                                            gamma_adj   :=  ANGL_L( k );
                                            do_stage    :=  k < N_LNR;
                    when    HPRBLC_T    =>  beta_adj    :=  shift_right( w.alpha, SHFT_H( k ) );
                                            alpha_adj   :=  shift_right( w.beta,  SHFT_H( k ) );
                                            gamma_adj   :=  ANGL_H( k );
                                            do_stage    :=  k < N_HPRBLC;
        end case;

        if (not en or not do_stage) then
            -- skip this stage
            beta_adj        :=  to_fixed( 0.0 );
            alpha_adj       :=  to_fixed( 0.0 );
            gamma_adj       :=  to_fixed( 0.0 );
        end if;

        -- direction to shift (sigma_k)
        if   (vctr_m)       then    sigma_k :=  (w.alpha( INTRNL_BIT_N - 1 ) xor w.beta( INTRNL_BIT_N - 1 )) = '1';
        else                        sigma_k :=  w.gamma( INTRNL_BIT_N - 1 ) = '0';
        end if;

        -- adjust components
        alpha_sub       :=  (m = CRCLR_T and sigma_k) or (m = HPRBLC_T and not sigma_k);
        return  ( alpha =>  add_sub( w.alpha,   alpha_adj,  alpha_sub   ),
                  beta  =>  add_sub( w.beta,    beta_adj,   not sigma_k ),
                  gamma =>  add_sub( w.gamma,   gamma_adj,  sigma_k     )  );
    end function;

    --IO_SIGNALS--------------------------------------------------------------------------------------------------------
    -- registered inputs and outputs
    signal      x_r, y_r, r_r   :   std_logic_vector( END_BIT_N - 1 downto 0 )  :=  ( others => '0' );
    signal      fn_r            :   fn_t                                        :=  ( others => '0' );

    -- input / output value type
    subtype     io_t            is  std_logic_vector( INT_BIT_N + FRAC_BIT_N downto 0 );

    ---- `to_io`
    --  Converts the internal word type `word_t` to the input / output type, `io_t`; internal representation prevents
    --  overflow / underflow issues.
    function    to_io( word : word_t )                      return  io_t is
        variable    rslt        :   io_t;                   -- result (ISE needs this, for some reason)
    begin
        rslt    :=  std_logic_vector( word( word'high - MSB_BIT_N downto LSB_BIT_N ) );
        return  rslt;
    end function;

    --CORDIC-STAGE-SIGNALS----------------------------------------------------------------------------------------------
    signal      w_arr           :   vec3_arr( 0 to N_MAX );                             -- array of temporary vectors
    signal      c_arr           :   ctrl_arr( 0 to N_MAX );                             -- array of current controls

    ---- `pass_2_entry`
    --  Determines the initial entry into the second pass array of temporary vectors. Makes sure that gamma will start
    --  at zero (avoid the slight leftover angle from pass 1 you'll get due to the finite sum to find the angles)
    --
    --  @param      w_f             final value of w
    --  @param      ctrl            controls (checks whether to repass or not)
    --  @return                     second pass entry
    function    pass_2_entry( w_f : vec3_t; ctrl : ctrl_t ) return  vec3_t is
    begin
        if   (ctrl.repass)      then    return  ( alpha => w_f.alpha, beta => w_f.beta, gamma => to_fixed( 0.0 ));
        else                            return  w_f;
        end if;
    end function;

    signal      w_arr_2         :   vec3_arr  ( 0 to N_LNR );                           -- second pass array
    signal      c_arr_2         :   ctrl_2_arr( 0 to N_LNR );                           -- second pass repass control

    ---- `pass_2_ctrl`
    --  Determines the second pass controls; we only need to worry about the function return type and whether we repass,
    --  so this is all we keep track of.
    --
    --  @param      ctrl            controls
    --  @return                     second pass controls
    function    pass_2_ctrl( ctrl : ctrl_t )                return  ctrl_2_t is
    begin
        return  ( rtrn => ctrl.rtrn, repass => ctrl.repass );
    end function;

begin
    --IO_REGISTER-------------------------------------------------------------------------------------------------------
    --  Register input / output.
    reg_in : process(clk)
    begin   if (rising_edge(clk)) then
        -- register inputs and outputs
        x_r     <=  x;
        y_r     <=  y;
        fn_r    <=  fn;
        r       <=  r_r;
    end if; end process reg_in;

    --SETUP-------------------------------------------------------------------------------------------------------------
    --  Decode function code, and set up our initial vector w_0.
    setup : process(x_r, y_r, fn_r)
        variable    x_in, y_in  :   word_t;                                     -- reformatted x and y inputs
        variable    w_0         :   vec3_t;                                     -- initial vector
        variable    w_0_pre     :   vec3_t;                                     -- pre-rotated w_0
        variable    ctrl_var    :   ctrl_t;                                     -- control signals
    begin
        -- reformat x and y
        x_in    :=  shift_left( resize( signed(x_r), INTRNL_BIT_N ), LSB_BIT_N );
        y_in    :=  shift_left( resize( signed(y_r), INTRNL_BIT_N ), LSB_BIT_N );

        -- rotate w already (through +- pi/2) for sin, cos, and tan
        w_0_pre.alpha   :=  to_fixed( 0.0 );
        if   (x_in( INTRNL_BIT_N - 1 ) = '0')   then    w_0_pre.beta    :=  K_C;                    -- positive x_in
        else                                            w_0_pre.beta    :=  K_C_NEG;                -- negative x_in
        end if;
        w_0_pre.gamma   :=  add_sub( x_in, to_fixed( MATH_PI / 2.0 ), x_in( INTRNL_BIT_N - 1) = '0' );

        -- set initial values
        case    fn_r is     when FN_SIN             =>  ctrl_var    :=  ( m         =>  CRCLR_T,
                                                                          rtrn      =>  BETA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  w_0_pre;
                            when FN_COS             =>  ctrl_var    :=  ( m         =>  CRCLR_T,
                                                                          rtrn      =>  ALPHA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  w_0_pre;
                            when FN_TAN             =>  ctrl_var    :=  ( m         =>  CRCLR_T,
                                                                          rtrn      =>  GAMMA_T,
                                                                          repass    =>  true,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  w_0_pre;
                            when FN_MUL             =>  ctrl_var    :=  ( m         =>  LNR_T,
                                                                          rtrn      =>  BETA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  ( alpha     =>  x_in,
                                                                          beta      =>  to_fixed( 0.0 ),
                                                                          gamma     =>  y_in                         );
                            when FN_SINH            =>  ctrl_var    :=  ( m         =>  HPRBLC_T,
                                                                          rtrn      =>  BETA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  ( alpha     =>  K_H,
                                                                          beta      =>  to_fixed( 0.0 ),
                                                                          gamma     =>  x_in                         );
                            when FN_COSH            =>  ctrl_var    :=  ( m         =>  HPRBLC_T,
                                                                          rtrn      =>  ALPHA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  ( alpha     =>  K_H,
                                                                          beta      =>  to_fixed( 0.0 ),
                                                                          gamma     =>  x_in                         );
                            when FN_TANH            =>  ctrl_var    :=  ( m         =>  HPRBLC_T,
                                                                          rtrn      =>  GAMMA_T,
                                                                          repass    =>  true,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  ( alpha     =>  K_H,
                                                                          beta      =>  to_fixed( 0.0 ),
                                                                          gamma     =>  x_in                         );
                            when FN_EXP             =>  ctrl_var    :=  ( m         =>  HPRBLC_T,
                                                                          rtrn      =>  BETA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  ( alpha     =>  K_H,
                                                                          beta      =>  K_H,
                                                                          gamma     =>  x_in                         );
                            when FN_DIV             =>  ctrl_var    :=  ( m         =>  LNR_T,
                                                                          rtrn      =>  GAMMA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  true                         );
                                                        w_0         :=  ( alpha     =>  x_in,
                                                                          beta      =>  y_in,
                                                                          gamma     =>  to_fixed( 0.0 )              );
                            when FN_ATAN            =>  ctrl_var    :=  ( m         =>  CRCLR_T,
                                                                          rtrn      =>  GAMMA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  true                         );
                                                        w_0         :=  ( alpha     =>  to_fixed( 1.0 ),
                                                                          beta      =>  x_in,
                                                                          gamma     =>  to_fixed( 0.0 )              );
                            when FN_ATANH           =>  ctrl_var    :=  ( m         =>  HPRBLC_T,
                                                                          rtrn      =>  GAMMA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  true                         );
                                                        w_0         :=  ( alpha     =>  to_fixed( 1.0 ),
                                                                          beta      =>  x_in,
                                                                          gamma     =>  to_fixed( 0.0 )              );
                            when FN_LN              =>  ctrl_var    :=  ( m         =>  HPRBLC_T,
                                                                          rtrn      =>  SLL_GAMMA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  true                         );
                                                        w_0         :=  ( alpha     =>  add_sub( x_in,
                                                                                                 to_fixed( 1.0 ),
                                                                                                 false            ),
                                                                          beta      =>  add_sub( x_in,
                                                                                                 to_fixed( 1.0 ),
                                                                                                 true             ),
                                                                          gamma     =>  to_fixed( 0.0 )              );
                            when FN_SQRT            =>  ctrl_var    :=  ( m         =>  HPRBLC_T,
                                                                          rtrn      =>  ALPHA_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  true                         );
                                                        w_0         :=  ( alpha     =>  add_sub( x_in,
                                                                                                 C_SQRT,
                                                                                                 false   ),
                                                                          beta      =>  add_sub( x_in,
                                                                                                 C_SQRT,
                                                                                                 true    ),
                                                                          gamma     =>  to_fixed( 0.0 )              );
                            when others             =>  ctrl_var    :=  ( m         =>  CRCLR_T,
                                                                          rtrn      =>  NULL_T,
                                                                          repass    =>  false,
                                                                          vctr      =>  false                        );
                                                        w_0         :=  ( alpha     =>  to_fixed( 0.0 ),
                                                                          beta      =>  to_fixed( 0.0 ),
                                                                          gamma     =>  to_fixed( 0.0 )              );
        end case;

        -- place initial values into first slot wire
        w_arr( 0 )          <=  w_0;
        c_arr( 0 )          <=  ctrl_var;
    end process setup;

    --CORDIC-PASSES-----------------------------------------------------------------------------------------------------
    --  Passes through the cordic algorithm (seen via cordic stage); tan and tanh need to be divided, which we can't
    --  easily do, so we repass it through the cordic algorithm.
    pass_1 : for k in 0 to N_MAX - 1 generate
        -- first pass (let controls just pass through)
        w_arr( k + 1 )      <=  cordic_stage( w_arr( k ),   k, c_arr( k ).m, c_arr( k ).vctr, true                );
        c_arr( k + 1 )      <=  c_arr( k );
    end generate;

    -- place initial values into first slot wire for second pass
    w_arr_2( 0 )            <=  pass_2_entry( w_arr( N_MAX ), c_arr( N_MAX ) );
    c_arr_2( 0 )            <=  pass_2_ctrl ( c_arr( N_MAX ) );
    pass_2 : for k in 0 to N_LNR - 1 generate
        -- second pass (always linear, as dividing)
        w_arr_2( k + 1 )    <=  cordic_stage( w_arr_2( k ), k, LNR_T,        true,            c_arr_2( k ).repass );
        c_arr_2( k + 1 )    <=  c_arr_2( k );
    end generate;

    --OUTPUT------------------------------------------------------------------------------------------------------------
    --  Take the final value we have, choose the correct output, and then trim it and latch it in `r_r`.
    output : process( w_arr_2, c_arr_2 )
        variable    w_f         :   vec3_t;                                     -- final `w` value
        variable    ctrl_f      :   ctrl_2_t;                                   -- final ctrl values
        variable    r_intrnl    :   word_t;                                     -- `r`, in internal format
    begin
        -- final value of w
        w_f     :=  w_arr_2( N_LNR );
        ctrl_f  :=  c_arr_2( N_LNR );

        -- r, with internal formatting
        case    ctrl_f.rtrn is  when ALPHA_T        =>  r_intrnl    :=  w_f.alpha;
                                when BETA_T         =>  r_intrnl    :=  w_f.beta;
                                when GAMMA_T        =>  r_intrnl    :=  w_f.gamma;
                                when SLL_GAMMA_T    =>  r_intrnl    :=  shift_left( w_f.gamma, 1 );
                                when others         =>  r_intrnl    :=  to_fixed( 0.0 );
        end case;

        -- convert and latch output
        r_r     <=  to_io( r_intrnl );
    end process output;
end rtl;
