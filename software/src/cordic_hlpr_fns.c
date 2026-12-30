/**
 * src/cordic_hlpr_fns.c
 * Cordic helper functions.
 */

#include    "cordic_hlpr_fns.h"

/**
 * Computs ceil(lg(n)).
 *
 * @param      n               number to ceil(lg(n)); positive
 * @return                     ceil(lg(n)).
 */
unsigned ceil_lg(const unsigned n) {                                            // `ceil_lg`
    unsigned    rslt    =   0;
    unsigned    pwr     =   1;
    while (pwr < n) {
        pwr     <<= 1;
        ++rslt;
    }
    return  rslt;
}
