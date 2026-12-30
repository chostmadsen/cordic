/**
 * inc/types.h
 * CORDIC types and type conversions. Further documentation @ src/types.c
 */

#pragma once

#include    <math.h>                                                            // IWYU pragma: keep
#include <stddef.h>
#include    <stdint.h>
#include    <inttypes.h>

/*-FIXED-POINT-TYPES--------------------------------------------------------------------------------------------------*/

// real format
typedef     double                          real_t;
#define     REAL_FMT                        "%lf"

// functions (double format)
#define     round_real(val)                 (round(val))
#define     pow_real(x, y)                  (pow(x, y))

#define     cos_real(x)                     (cos(x))
#define     sin_real(x)                     (sin(x))
#define     cosh_real(x)                    (cosh(x))
#define     sinh_real(x)                    (sinh(x))
#define     atan_real(x)                    (atan(x))
#define     atanh_real(x)                   (atanh(x))
#define     tan_real(x)                     (tan(x))
#define     tanh_real(x)                    (tanh(x))
#define     exp_real(x)                     (exp(x))
#define     ln_real(x)                      (log(x))
#define     sqrt_real(x)                    (sqrt(x))

// fixed formats (pack high so negatives are not manually done)
typedef     int64_t                         fixed_v_t;
typedef     uint64_t                        ufixed_v_t;
#define     uFIXED_FMT                      PRIu64

constexpr   unsigned    MAX_WDTH            =   64;                             // maximum width of a fixed point item
constexpr   ufixed_v_t  ONE                 =   UINT64_C(1);                    // one value
constexpr   ufixed_v_t  MAX_BIT             =   (ONE << (MAX_WDTH - 1));        // maximum fixed point value

constexpr   real_t      PI_OVR_2            =   1.57079632679489661923;         // pi / 2

/*-FIXED-POINT-STRUCTS------------------------------------------------------------------------------------------------*/

typedef struct {                                                                // fixed point formatter type
    unsigned    int_bit_n,   frac_bit_n;
} fixed_pt_fmt_t;

typedef struct {                                                                // fixed point type
    fixed_pt_fmt_t      format;
    fixed_v_t           val;
} fixed_pt_t;

/*-ARRAY-STRUCTS------------------------------------------------------------------------------------------------------*/

typedef struct {                                                                // natural array
    unsigned            size;
    unsigned           *arr;
} nat_arr;

typedef enum {                                                                  // mode types
    hprblc_t, lnr_t, crclr_t
} mode_et;

typedef enum {                                                                  // return type
    alpha_t, beta_t, gamma_t, sll_gamma_t, null_t
} rtrn_t;

typedef struct {                                                                // word array
    unsigned            size;
    fixed_v_t          *arr;
} word_arr;

typedef struct {                                                                // vector 3
    fixed_v_t           alpha;
    fixed_v_t           beta;
    fixed_v_t           gamma;
} vec3_t;

typedef struct {                                                                // control
    mode_et             m;
    rtrn_t              rtrn;
    bool                repass;
    bool                vctr;
} ctrl_t;

typedef struct {                                                                // second pass control
    rtrn_t              rtrn;
    bool                repass;
} ctrl_2_t;

typedef struct {                                                                // second pass ctrl array
    unsigned            size;
    ctrl_2_t           *arr;
} ctrl_2_arr;

/*-CONVERSIONS--------------------------------------------------------------------------------------------------------*/

[[nodiscard]] fixed_v_t to_fixed_v(real_t flt, fixed_pt_fmt_t fmt);             // `to_fixed_v`
[[nodiscard]] fixed_pt_t to_fixed(real_t real, fixed_pt_fmt_t fmt);             // `to_fixed`
[[nodiscard]] fixed_v_t fixed_convert_v(fixed_pt_t from, fixed_pt_fmt_t to);    // `fixed_convert_v`
[[nodiscard]] fixed_pt_t fixed_convert(fixed_pt_t from, fixed_pt_fmt_t to);     // `fixed_convert`
[[nodiscard]] real_t to_real(fixed_pt_t fixed);                                 // `to_real`

/*-PRINTERS-----------------------------------------------------------------------------------------------------------*/

void print_bin(ufixed_v_t val, unsigned bits);                                  // `print_bin`
void print_fixed_bin(fixed_pt_t fixed);                                         // `print_fixed_bin`
