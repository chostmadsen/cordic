/**
 * src/types.c
 * CORDIC types and type conversions.
 */

#include    <stdio.h>

#include    "diagonstics.h"
#include    "types.h"

/*-CONVERSIONS--------------------------------------------------------------------------------------------------------*/

/**
 * Converts floating point to fixed-point (value only).
 *
 * @param       flt             floating point to convert
 * @param       fmt             fixed point format
 * @return                      fixed-point (value only)
 */
[[nodiscard]] fixed_v_t to_fixed_v(const real_t flt, const fixed_pt_fmt_t fmt) {// `to_fixed_v`
    msg_assert(fmt.int_bit_n + fmt.frac_bit_n + 1 <= MAX_WDTH, "fixed point width too large");

    // find ranges
    const   real_t      lsb_v   =   pow_real(2.0, -(int)fmt.frac_bit_n);
    const   uint64_t    rng_v   =   (1 << fmt.int_bit_n);
    // value caps
    const   real_t      min_v   =   -(int)rng_v;
    const   real_t      max_v   =   rng_v - lsb_v;
    msg_assert(min_v <= flt && flt <= max_v, "`flt` out of allowed range");

    // convert and return fixed-point value
    const   real_t      uflt    =   (flt < 0.0) ? -flt : flt;
    const   fixed_v_t   lo_shft =   (fixed_v_t)(round_real(uflt * pow_real(2.0, fmt.frac_bit_n)));
    const   fixed_v_t   packed  =   lo_shft << (MAX_WDTH - 1 - fmt.int_bit_n - fmt.frac_bit_n);
    return  (flt < 0.0) ? -packed : packed;
}

/**
 * Converts floating point to fixed-point.
 *
 * @param       flt             floating point to convert
 * @param       fmt             fixed point format
 * @return                      fixed-point
 */
[[nodiscard]] fixed_pt_t to_fixed(const real_t flt, const fixed_pt_fmt_t fmt) { // `to_fixed`
    // convert and return fixed point
    return  (fixed_pt_t){ .format={ .int_bit_n=fmt.int_bit_n, .frac_bit_n=fmt.frac_bit_n }, .val=to_fixed_v(flt, fmt) };
}

/**
 * Convert fixed point formats (value only).
 *
 * @param       from            fixed point to convert from
 * @param       to              format to convert to
 * @return                      converted fixed point (value only)
 */
[[nodiscard]] fixed_v_t fixed_convert_v( const fixed_pt_t     from,
                                         const fixed_pt_fmt_t to    ) {         // `fixed_convert_v`
    msg_assert(to.int_bit_n + to.frac_bit_n + 1 <= MAX_WDTH, "fixed point width too large");

    // fixed-point mask
    const   fixed_v_t   mask        =   (MAX_BIT - 1) & ~((MAX_BIT - 1) >> (to.int_bit_n + to.frac_bit_n));
    // shift over value
    const   int         shft        =   (int)from.format.int_bit_n - (int)to.int_bit_n;
    const   fixed_v_t   from_uval   =   (from.val < 0) ? -from.val : from.val;
    fixed_v_t           shft_v      =   ((shft <= 0) ? from_uval >> -shft : from_uval << shft) & mask;
    
    // convert and return fixed-point value
    return  (from.val < 0) ? -shft_v : shft_v;
}

/**
 * Convert fixed point formats.
 *
 * @param       from            fixed point to convert from
 * @param       to              format to convert to
 * @return                      converted fixed point
 */
[[nodiscard]] fixed_pt_t fixed_convert( const fixed_pt_t     from,
                                        const fixed_pt_fmt_t to    ) {          // `fixed_convert`
    return  (fixed_pt_t){ .format={ .int_bit_n=to.int_bit_n, .frac_bit_n=to.frac_bit_n},
                          .val=fixed_convert_v(from, to)                                 };
}


/*
 * Converts fixed-point to floating point.
 *
 * @param       fixed           fixed-point to convert
 * @return                      floating point format
 */
[[nodiscard]] real_t to_real(const fixed_pt_t fixed) {                          // `to_real`
    // verify format
    const       fixed_pt_fmt_t  fmt         =   fixed.format;
    msg_assert(fmt.int_bit_n + fmt.frac_bit_n + 1 <= MAX_WDTH, "fixed point width too large");

    // make unsigned
    const       ufixed_v_t      ufixed      =   (fixed.val < 0) ? -(ufixed_v_t)fixed.val : (ufixed_v_t)fixed.val;
    // undo high pack and real convert
    const       ufixed_v_t      ulo_fixed   =   ufixed >> (MAX_WDTH - 1 - fmt.int_bit_n - fmt.frac_bit_n);
    const       real_t          ureal       =   (real_t)ulo_fixed * pow_real(2.0, -(int)fmt.frac_bit_n);
    return  (fixed.val < 0) ? -ureal : ureal;
}

/*-PRINTERS-----------------------------------------------------------------------------------------------------------*/

/**
 * Prints the value with the given number of bits.
 *
 * @param       val             value to print
 * @param       bits            number of bits
 */
void print_bin(const ufixed_v_t val, const unsigned bits) {                     // `print_bin`
    if (bits == 0)              return;
    for (ufixed_v_t i = ONE << (bits - 1); i; i >>= 1) {
        // print binary values
        if   (val & i)          fputs("\x1b[22m1", stdout);
        else                    fputs("\x1b[2m0", stdout);
    }
    fputs("\x1b[22m", stdout);
}

/**
 * Prints a fixed-point number in binary.
 *
 * @param       fixed           fixed-point to print
 */
void print_fixed_bin(const fixed_pt_t fixed) {                                  // `print_fixed_bin`
    // verify format
    const       fixed_pt_fmt_t  fmt         =   fixed.format;
    msg_assert(fmt.int_bit_n + fmt.frac_bit_n + 1 <= MAX_WDTH, "fixed point width too large");

    // print sign
    fputs((fixed.val & MAX_BIT) ? "\x1b[22m-\x1b[22m" : "\x1b[2m+\x1b[22m", stdout);
    // prnt fractional and integer bits
    print_bin((ufixed_v_t)(fixed.val >> (MAX_WDTH - 1 - fmt.int_bit_n)), fmt.int_bit_n);
    fputc('.', stdout);
    print_bin((ufixed_v_t)(fixed.val >> (MAX_WDTH - 1 - fmt.int_bit_n - fmt.frac_bit_n)), fmt.frac_bit_n);
}
