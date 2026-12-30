/**
 * inc/cordic.h
 * Fixed point CORDIC calculator. Further documentation @ src/cordic.c
 */

#pragma once

#include    "types.h"
#include    "diagonstics.h"

/*-CORDIC-FN_CODES----------------------------------------------------------------------------------------------------*/

#define FN_T        /* fn, str, op_num */                                                                              \
    X( fn_cos,      "cos  ",    1 )                                                                                    \
    X( fn_sin,      "sin  ",    1 )                                                                                    \
    X( fn_mul,      "mul  ",    2 )                                                                                    \
    X( fn_cosh,     "cosh ",    1 )                                                                                    \
    X( fn_sinh,     "sinh ",    1 )                                                                                    \
    X( fn_div,      "div  ",    2 )                                                                                    \
    X( fn_atan,     "atan ",    1 )                                                                                    \
    X( fn_atanh,    "atanh",    1 )                                                                                    \
    X( fn_tan,      "tan  ",    1 )                                                                                    \
    X( fn_tanh,     "tanh ",    1 )                                                                                    \
    X( fn_exp,      "exp  ",    1 )                                                                                    \
    X( fn_ln,       "ln   ",    1 )                                                                                    \
    X( fn_sqrt,     "sqrt ",    1 )

typedef enum : unsigned {                                                       // function codes
#define X( fn, _str, _op_num )  fn,
    FN_T
#undef  X
} fn_t;

/**
 * Prints the associated function for a function code.
 *
 * @param       fn              function code
 */
[[maybe_unused]] static void print_fn_t(const fn_t fn) {                        // `print_fn_t`
    switch (fn) {
#define X( fn, str, _op_num )   case fn:    fputs(str, stdout); break;
        FN_T
#undef  X
        default:    msg_assert(false, "invalid function code");
    }
}

/**
 * Prints the operand number for a function code.
 *
 * @param       fn              function code
 */
[[maybe_unused]] [[nodiscard]] static int op_num_fn_t(const fn_t fn) {          // `op_num_fn_t
    switch (fn) {
#define X( fn, _str, op_num )   case fn:    return  op_num;
        FN_T
#undef  X
        default:    msg_assert(false, "invalid function code");
    }
}

/*-CORDIC-STRUCT------------------------------------------------------------------------------------------------------*/

typedef struct {                                                                // cordic type
    fixed_pt_fmt_t      io_t;
    fixed_pt_fmt_t      word_t;

    // number of passes
    unsigned            n_crclr;
    unsigned            n_lnr;
    unsigned            n_hprblc;
    unsigned            n_max;

    // shifts (all other shift sequences are just the sequence from 0 of natural numbers)
    nat_arr             hprblc_shfts;

    // angle tables
    word_arr            angl_c;
    word_arr            angl_l;
    word_arr            angl_h;

    // gains (linear gain is 1, K_L = 1)
    fixed_v_t           k_c;
    fixed_v_t           k_c_neg;
    fixed_v_t           k_h;

    // square root constant
    fixed_v_t           c_sqrt;
} cordic_t;

/*-CORDIC-ITEM-CREATION-----------------------------------------------------------------------------------------------*/

[[nodiscard]] cordic_t new_cordic(fixed_pt_fmt_t fmt);                          // `new_cordic`
void free_cordic(cordic_t *cordic);                                             // `free_cordic`

/*-CORDIC-FULL--------------------------------------------------------------------------------------------------------*/

[[nodiscard]] fixed_v_t cordic_full_v( const cordic_t  *cordic, fixed_v_t x, 
                                             fixed_v_t  y,      fn_t      fn ); // `cordic_full_v`
[[nodiscard]] fixed_pt_t cordic_full( const cordic_t   *cordic,
                                            fixed_pt_t  x, 
                                            fixed_pt_t  y,
                                            fn_t        fn      );              // `cordic_full`
