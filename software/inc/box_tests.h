/**
 * inc/box_tests.h
 * Test cordic calculator among inputs on a box. Further documentation @ src/box_tests.c
 */

#pragma once

#include    "types.h"
#include    "cordic.h"

/*-RANGE-STRUCTS------------------------------------------------------------------------------------------------------*/

typedef struct {                                                                // test ranges
    real_t      min,    max,    step;
} range_t;

/*-RANGES-------------------------------------------------------------------------------------------------------------*/

[[nodiscard]] range_t find_range(const cordic_t *cordic, unsigned steps);       // `find_range`

/*-REAL-FUNCTION-PASS-------------------------------------------------------------------------------------------------*/

[[nodiscard]] real_t real_fn(fn_t code, real_t x, real_t y);                    // `real_fn`
[[nodiscard]] bool is_valid_pt(const cordic_t *cordic, real_t flt);             // `is_valid_pt`

/*-PRINTERS-----------------------------------------------------------------------------------------------------------*/

void print_err_bin(ufixed_v_t val, unsigned bits);                              // `print_err_bin`
void print_error_bin(fixed_pt_t fixed, bool pos);                               // `print_error_bin`
