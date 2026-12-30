/**
 * src/main.c
 * Main cordic passes.
 */

#include    <stdlib.h>
#include    <stdio.h>
#include    <errno.h>
#include    <limits.h>

#include    "cordic.h"
#include    "types.h"
#include    "box_tests.h"

/*-PARSERS------------------------------------------------------------------------------------------------------------*/

/**
 * Checks whether the passed string is unsigned or not, setting `out` if it is a valid unsigned item.
 *
 * @param       str             string to parse
 * @param       out             set unsigned value
 * @return                      whether the string is unsigned
 */
[[nodiscard]] static bool is_unsigned_( const char     *const str, 
                                              unsigned *const out  ) {          // `is_unsigned_`
    // setup items
    if (str == nullptr || *str == '\0')                         return  false;
    char    *endptr;
    errno                   =   0;

    // parse number
    const   long    val     =   strtol(str, &endptr, 10);
    if (errno == ERANGE || INT_MAX < val || val < 0)            return  false;
    if (endptr == str || *endptr != '\0')                       return  false;

    // return unsigned
    *out                    =   (unsigned)val;
    return  true;
}

/*-MAIN---------------------------------------------------------------------------------------------------------------*/

/**
 * Main call to cordic items; write actual test bench in vhdl. Pass fixed-point format from command line.
 *
 * @param       argc            argc
 * @param       argv            <int_bit_n> <frac_bit_n>
 * @return                      status code
 */
int main(const int argc, const char *const *const argv) {                       // `main`
    // parse arguments
    if (argc != 3) {
        fprintf(stderr, "usage : %s <int_bit_n> <frac_bit_n>\n", argv[0]);
        return  1;
    }
    unsigned                int_n;
    unsigned                frac_n;
    if (!is_unsigned_(argv[1], &int_n)) {
        fprintf(stderr, "invalid number of integer bits\n");
        return  1;
    }
    if (!is_unsigned_(argv[2], &frac_n)) {
        fprintf(stderr, "invalid number of fractional bits\n");
        return  1;
    }

    // define cordic item
    const   fixed_pt_fmt_t  fmt     =   { .int_bit_n=int_n, .frac_bit_n=frac_n };
    cordic_t                cordic  =   new_cordic(fmt);

    // find test ranges
    const   unsigned        steps   =   40;
    const   range_t         rnge    =   find_range(&cordic, steps);
    fputs("\x1b[0m", stdout);

    // loop over 
    for (unsigned fn = fn_cos; fn <= fn_sqrt; ++fn) {
        for (unsigned i = 0; i < 120; ++i)          fputc('-', stdout);
        fputc('\n', stdout);
        for (real_t x_r = rnge.min; x_r <= rnge.max; x_r += rnge.step) {
            for (real_t y_r = rnge.min; y_r <= rnge.max; y_r += rnge.step) {
                // print function
                print_fn_t(fn);

                // log inputs
                const   fixed_pt_t      x       =   to_fixed(x_r, fmt);
                printf(" [%s" REAL_FMT " : " , (x_r < 0.0) ? "" : "+", x_r);
                print_fixed_bin(x);
                const   fixed_pt_t      y       =   to_fixed(y_r, fmt);
                printf(", %s" REAL_FMT " : " , (y_r < 0.0) ? "" : "+", y_r);
                print_fixed_bin(y);

                // find actual output
                const   real_t          expct_r =   real_fn(fn, x_r, y_r);
                fputs("] -> [", stdout);
                printf("%s" REAL_FMT " : ", (expct_r < 0.0) ? "" : "+", expct_r);
                if (!is_valid_pt(&cordic, expct_r)) {
                    // invalid point
                    fputs("\x1b[2mskip\x1b[0m]\n", stdout);
                    // not multi-op; just skip the rest
                    if (op_num_fn_t(fn) == 1)       break;
                    continue;
                }
                const   fixed_pt_t      expct   =   to_fixed(expct_r, fmt);
                print_fixed_bin(expct);
                fputs("] (", stdout);

                // cordic pass
                const   fixed_pt_t      out     =   cordic_full(&cordic, x, y, fn);
                const   real_t          out_r   =   to_real(out);
                printf("%s" REAL_FMT " : ", (out_r < 0.0) ? "" : "+", out_r);
                print_fixed_bin(out);
                fputs(") ", stdout);

                // difference
                const   fixed_pt_t      diff    =   { .val=(expct.val < out.val) ? out.val - expct.val
                                                                                 : expct.val - out.val, .format=fmt };
                print_error_bin(diff, expct.val > out.val);
                const   real_t          diff_r  =   to_real((fixed_pt_t){ .val=(expct.val < out.val) ? diff.val
                                                                                                     : -diff.val,
                                                                          .format=fmt                             });
                printf(" : %s" REAL_FMT "\x1b[0m", (diff_r == 0.0) ? "\x1b[2m "
                                                                   : (diff_r < 0) ? "\x1b[0m"
                                                                                  : "\x1b[0m+", diff_r );

                // not multi-op; just skip the rest
                fputs("\x1b[0m\n", stdout);
                if (op_num_fn_t(fn) == 1)           break;
            }
        }
    }

    free_cordic(&cordic);
    return  0;
}
