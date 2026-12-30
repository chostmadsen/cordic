/**
 * src/box_tests.c
 * Test cordic calculator among inputs on a box.
 */

#include    "diagonstics.h"
#include    "types.h"
#include    "cordic.h"
#include    "box_tests.h"

/*-RANGES-------------------------------------------------------------------------------------------------------------*/

/**
 * Find the ranges of the box to test the inputs on.
 *
 * @param       cordic          cordic entity
 * @return                      cordic test ranges
 */
[[nodiscard]] range_t find_range( const cordic_t *const cordic,
                                  const unsigned        steps   ) {             // `find_range`
    // get io format
    const   fixed_pt_fmt_t  fmt     =   cordic->io_t;

    // find ranges
    const   real_t          lsb_v   =   pow_real(2.0, -(int)fmt.frac_bit_n);
    const   uint64_t        rng_v   =   (1 << fmt.int_bit_n);
    range_t                 rtrn    =   { .min=-(int)rng_v, .max=rng_v - lsb_v };
    // the floating point error accumulation is suprisingly bad here; fix for vhdl
    rtrn.step                       =   (rtrn.max - rtrn.min) / (real_t)steps;
    return  rtrn;
}

/*-REAL-FUNCTION-PASS-------------------------------------------------------------------------------------------------*/

/**
 * Computes the value of some function that the cordic calculator should compute, in real formatl.
 *
 * @param       code            function code
 * @param       x               operand x
 * @param       y               operand y
 * @return                      real result
 */
[[nodiscard]] real_t real_fn(const fn_t code, const real_t x, const real_t y) { // `real_fn`
    switch (code) { case fn_cos:        return  cos_real(x);        break;
                    case fn_sin:        return  sin_real(x);        break;
                    case fn_mul:        return  x * y;              break;
                    case fn_cosh:       return  cosh_real(x);       break;
                    case fn_sinh:       return  sinh_real(x);       break;
                    case fn_div:        return  y / x;              break;
                    case fn_atan:       return  atan_real (x);      break;
                    case fn_atanh:      return  atanh_real(x);      break;
                    case fn_tan:        return  tan_real  (x);      break;
                    case fn_tanh:       return  tanh_real (x);      break;
                    case fn_exp:        return  exp_real  (x);      break;
                    case fn_ln:         return  ln_real   (x);      break;
                    case fn_sqrt:       return  sqrt_real (x);      break;
                    default:            msg_assert(false, "invalid function code");
    }
}

/*-TEST-RANGES--------------------------------------------------------------------------------------------------------*/

/**
 * Checks if the given output point is a valid point for cordic.
 *
 * @param       cordic          cordic entity
 * @param       flt             point
 * @return                      whether the point is valid
 */
[[nodiscard]] bool is_valid_pt( const cordic_t *const cordic,
                                const real_t          flt     ) {               // `is_valid_pt`
    // get io format
    const   fixed_pt_fmt_t  fmt     =   cordic->io_t;

    // find ranges
    const   real_t          lsb_v   =   pow_real(2.0, -(int)fmt.frac_bit_n);
    const   uint64_t        rng_v   =   (1 << fmt.int_bit_n);
    // value caps
    const   real_t          min_v   =   -(int)rng_v;
    const   real_t          max_v   =   rng_v - lsb_v;
    return  min_v <= flt && flt <= max_v;
}

/*-PRINTERS-----------------------------------------------------------------------------------------------------------*/

/**
 * Prints the error value with the given number of bits.
 *
 * @param       val             value to print
 * @param       bits            number of bits
 */
void print_err_bin(const ufixed_v_t val, const unsigned bits) {                 // `print_err_bin`
    if (bits == 0)              return;
    for (ufixed_v_t i = ONE << (bits - 1); i; i >>= 1) {
        // print binary values
        if   (val & i)          fputs("\x1b[22m\x1b[31m1", stdout);
        else                    fputs("\x1b[2m0", stdout);
    }
    fputs("\x1b[22m", stdout);
}

/**
 * Prints a fixed-point error in binary.
 *
 * @param       fixed           fixed-point error to print
 */
void print_error_bin(const fixed_pt_t fixed, const bool pos) {                  // `print_error_bin`
    // verify format
    const       fixed_pt_fmt_t  fmt         =   fixed.format;
    msg_assert(fmt.int_bit_n + fmt.frac_bit_n + 1 <= MAX_WDTH, "fixed point width too large");

    // print sign
    fputc((fixed.val == 0) ? ' ' : (pos) ? '-' : '+', stdout);
    // prnt fractional and integer bits
    print_err_bin((ufixed_v_t)(fixed.val >> (MAX_WDTH - 1 - fmt.int_bit_n)), fmt.int_bit_n);
    fputc('.', stdout);
    print_err_bin((ufixed_v_t)(fixed.val >> (MAX_WDTH - 1 - fmt.int_bit_n - fmt.frac_bit_n)), fmt.frac_bit_n);
    fputs("\x1b[0m", stdout);
}
