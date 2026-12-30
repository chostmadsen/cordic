/**
 * src/cordic.c
 * Fixed point CORDIC calculator.
 */

#include    <stdlib.h>

#include    "diagonstics.h"
#include    "types.h"
#include    "cordic_hlpr_fns.h"
#include    "cordic.h"

/*-ITERATION-NUMBERS--------------------------------------------------------------------------------------------------*/

/**
 * Computes the number of iterations for the hyperbolic system; since the normal sequence (0, 1, 2, ...) doesn't
 * converge, repeat a few (repeat_{k + 1} = 3 repeat_k + 1)
 *
 * @param       n               number of fractional bits + 1 (largest shift amount)
 * @return                      total number of iterations
 */
static unsigned hprblc_iter_n_(unsigned n) {                                    // `hprblc_iter_n`
    unsigned    rptd_iter   =   4;                          // current repeated iteration
    unsigned    n_rpts      =   0;                          // number of repeats
    while (rptd_iter <= n) {
        n_rpts      +=  1;
        rptd_iter   =   3 * rptd_iter + 1;
    }
    return  n + n_rpts;
}

/*-ROM-VALUE-COMPUTATION-SHIFT-SEQUENCES------------------------------------------------------------------------------*/

/**
 * Finds hyperbolic shift sequence (due to repeats and 1 indexing.); places the repeat values in to the array.
 *
 * @param       cordic          cordic item
 */
static void hprblc_shfts_(cordic_t *const cordic) {                             // `hprblc_shfts`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    // shift allocation
    nat_arr     shfts       =   { .size=cordic->n_hprblc, .arr=diag_calloc(cordic->n_hprblc, sizeof(unsigned)) };

    for (unsigned shft_v = 1, rpt_val = 4, i = 0; i < cordic->n_hprblc; ++shft_v) {
        shfts.arr[i++]      =   shft_v;                     // increment
        if (shft_v == rpt_val && i < cordic->n_hprblc) {
            shfts.arr[i++]  =   shft_v;                     // additional shift to add in
            rpt_val         =   3 * rpt_val + 1;            // next shift value recomp
        }
    }
    cordic->hprblc_shfts    =   shfts;                      // shifts found
}

/*--ROM-VALUE-COMPUTATION-ANGLES--------------------------------------------------------------------------------------*/

/**
 * Circular angles for all iterations (k is the index in the array).
 *
 * @param       cordic          cordic item
 */
static void crclr_angles_(cordic_t *const cordic) {                             // `crclr_angles`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    word_arr    angles      =   { .size=cordic->n_max, .arr=diag_calloc(cordic->n_max, sizeof(fixed_v_t)) };
    for (unsigned k = 0; k < cordic->n_crclr; ++k) {
        angles.arr[k]       =   to_fixed_v(atan_real(pow_real(2.0, -(int)k)), cordic->word_t);
    }
    cordic->angl_c          =   angles;
}

/**
 * Linear angles for all iterations (k is the index in the array).
 *
 * @param       cordic          cordic item
 */
static void lnr_angles_(cordic_t *const cordic) {                               // `lnr_angles`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    word_arr    angles      =   { .size=cordic->n_max, .arr=diag_calloc(cordic->n_max, sizeof(fixed_v_t)) };
    for (unsigned k = 0; k < cordic->n_lnr; ++k) {
        angles.arr[k]       =   to_fixed_v(pow_real(2.0, -(int)k), cordic->word_t);
    }
    cordic->angl_l          =   angles;
}

/**
 * Hyperbolic angles for all iterations (k is the index in the array).
 *
 * @param       cordic          cordic item
 */
static void hprblc_angles_(cordic_t *const cordic) {                            // `hprblc_angles`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    word_arr    angles      =   { .size=cordic->n_max, .arr=diag_calloc(cordic->n_max, sizeof(fixed_v_t)) };
    for (unsigned k = 0; k < cordic->n_hprblc; ++k) {
        const   real_t  pwr_2   =   pow_real(2.0, -(real_t)cordic->hprblc_shfts.arr[k]);
        angles.arr[k]           =   to_fixed_v(0.5 * ln_real((1.0 + pwr_2) / (1.0 - pwr_2)), cordic->word_t);
    }
    cordic->angl_h          =   angles;
}

/*-ROM-VALUE-COMPUTATION-GAINS----------------------------------------------------------------------------------------*/

/**
 * Computes the gain for circular modes. Takes it as we get to `N_CRCLR` iterations, the number of iterations for
 * circular modes.
 *
 * @param       cordic          cordic item
 */
static void crclr_gain_(cordic_t *const cordic) {                               // `crclr_gain`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    real_t      gain    =   1.0;
    for (unsigned k = 0; k < cordic->n_crclr; ++k) {
        gain            /=  sqrt_real(1.0 + pow_real(2.0, -2.0 * (int)k));
    }
    cordic->k_c         =   to_fixed_v(gain, cordic->word_t);
    cordic->k_c_neg     =   to_fixed_v(-gain, cordic->word_t);
}

/**
 * Computes the gain for hyperbolic modes. Takes it as we get to `N_HPRBLC` iterations, the number of iterations
 * for hyperbolic modes.
 *
 * @param       cordic          cordic item
 */
static real_t hprblc_gain_(cordic_t *const cordic) {                            // `hprblc_gain`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    real_t      gain    =   1.0;
    for (unsigned k = 0; k < cordic->n_hprblc; ++k) {
        gain            /=  sqrt_real(1.0 - pow_real(2.0, -2.0 * cordic->hprblc_shfts.arr[k]));
    }
    cordic->k_h         =   to_fixed_v(gain, cordic->word_t);
    return  gain;
}

/*-CORDIC-STAGE-SIGNALS-----------------------------------------------------------------------------------------------*/

/**
 * Determines the initial entry into the second pass array of temporary vectors. Makes sure that gamma will start
 * at zero (avoid the slight leftover angle from pass 1 you'll get due to the finite sum to find the angles)
 *
 * @param       w_f             final value of w
 * @param       ctrl            controls (checks whether to repass or not)
 * @return                      second pass entry
 */
[[nodiscard]] static vec3_t pass_2_entry_(const vec3_t w_f, const ctrl_t ctrl) {// `pass_2_entry_`
    if   (ctrl.repass)      return  (vec3_t){ .alpha=w_f.alpha, .beta=w_f.beta, .gamma=0 };
    else                    return  w_f;
}

/*-CORDIC-ITEM-CREATION-----------------------------------------------------------------------------------------------*/

/**
 * Creates a new CORDIC item. Computes the internal word type based on the format provided as `fmt`
 *
 * @param       fmt             fixed point format
 * @return                      new cordic item
 */
[[nodiscard]] cordic_t new_cordic(const fixed_pt_fmt_t fmt) {                   // `new_cordic`
    cordic_t    cordic  =   { .io_t={ .int_bit_n=fmt.int_bit_n, .frac_bit_n=fmt.frac_bit_n } };

    // one past fractional bits for convergence, with the sequence starting at 0.
    cordic.n_crclr      =   fmt.frac_bit_n + 2;
    cordic.n_lnr        =   fmt.frac_bit_n + 2;
    // with repeats, and with the sequence starting at 1.
    cordic.n_hprblc     =   hprblc_iter_n_(fmt.frac_bit_n + 1);
    cordic.n_max        =   (cordic.n_lnr > cordic.n_hprblc) ? cordic.n_lnr : cordic.n_hprblc;

    // number of extra bits to prevent over / underflow
    cordic.word_t       =   (fixed_pt_fmt_t){ .int_bit_n=fmt.int_bit_n + 2,
                                              .frac_bit_n=fmt.frac_bit_n + ceil_lg(cordic.n_max) };

    // shifts (all other shift sequences are just the sequence from 0 of natural numbers)
    hprblc_shfts_(&cordic);

    // angle tables
    crclr_angles_ (&cordic);
    lnr_angles_   (&cordic);
    hprblc_angles_(&cordic);

    // gains (linear gain is 1, K_L = 1)
    crclr_gain_ (&cordic);
    hprblc_gain_(&cordic);

    // factor out the gain K_H so we don't need to multiply this back in later
    cordic.c_sqrt   =   to_fixed_v(pow_real(hprblc_gain_(&cordic), 2.0) / 4.0, cordic.word_t);

    return  cordic;
}

/**
 * Frees a CORDIC item.
 *
 * @param       cordic          cordic item to free
 */
void free_cordic(cordic_t *const cordic) {                                      // `free_cordic`
    free(cordic->hprblc_shfts.arr);
    free(cordic->angl_c.arr);
    free(cordic->angl_l.arr);
    free(cordic->angl_h.arr);
}

/*-CORDIC-STAGE-------------------------------------------------------------------------------------------------------*/

/*
 * A singular stage of the CORDIC calculation. Can be skipped for the second pass (for tan / tanh).
 *
 * @param       cordic          cordic item
 * @param       w               vector input
 * @param       k               stage index
 * @param       m               mode (circular, linear, hyperbolic)
 * @param       vctr_m          whether to use vectoring mode
 * @param       en              whether to enable stage (zeros otherwise)
 */
[[nodiscard]] static vec3_t cordic_stage_( const cordic_t *const cordic,
                                           const vec3_t          w, 
                                           const unsigned        k,
                                           const mode_et         m, 
                                           const bool            vctr_m,
                                           const bool            en      ) {    // `cordic_stage`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    // determine adjustments to alpha, beta, and gamma
    fixed_v_t   beta_adj    =   { };
    fixed_v_t   alpha_adj   =   { };
    fixed_v_t   gamma_adj   =   { };
    bool        do_stage;
    switch (m) { case crclr_t:      beta_adj    =   w.alpha >> k;
                                    alpha_adj   =   w.beta  >> k;
                                    gamma_adj   =   cordic->angl_c.arr[k];
                                    do_stage    =   k < cordic->n_crclr;
                                    break;
                 case lnr_t:        beta_adj    =   w.alpha >> k;
                                    alpha_adj   =   to_fixed_v(0.0, cordic->word_t);
                                    gamma_adj   =   cordic->angl_l.arr[k];
                                    do_stage    =   k < cordic->n_lnr;
                                    break;
                 case hprblc_t:     beta_adj    =   w.alpha >> cordic->hprblc_shfts.arr[k];
                                    alpha_adj   =   w.beta  >> cordic->hprblc_shfts.arr[k];
                                    gamma_adj   =   cordic->angl_h.arr[k];
                                    do_stage    =   k < cordic->n_hprblc;
                                    break;
    }

    if (!en || !do_stage) {
        // skip this stage
        beta_adj    =   to_fixed_v(0.0, cordic->word_t);
        alpha_adj   =   to_fixed_v(0.0, cordic->word_t);
        gamma_adj   =   to_fixed_v(0.0, cordic->word_t);
    }

    bool        sigma_k;
    // direction to shift (sigma_k)
    if   (vctr_m)       sigma_k =   (w.alpha < 0) ^ (w.beta < 0);
    else                sigma_k =   w.gamma >= 0;

    // adjust components
    bool    alpha_sub   =   (m == crclr_t && sigma_k) || (m == hprblc_t && !sigma_k);
    return  (vec3_t) { .alpha=(alpha_sub) ? w.alpha - alpha_adj : w.alpha + alpha_adj,
                       .beta =(!sigma_k)  ? w.beta  - beta_adj  : w.beta  + beta_adj,
                       .gamma=(sigma_k)   ? w.gamma - gamma_adj : w.gamma + gamma_adj  };
}

/*-CORDIC-FULL--------------------------------------------------------------------------------------------------------*/

/**
 * Full CORDIC pass; operands outside of allowed range are undefined behavior (values only).
 *
 * @param       cordic          cordic entity (initialize with `new_cordic`)
 * @param       x               calculator operand x input (value only)
 * @param       y               calculator operand y input (value only)
 * @param       fn              function code
 * @return                      result of operation
 */
[[nodiscard]] fixed_v_t cordic_full_v( const cordic_t  *const cordic,
                                       const fixed_v_t        x, 
                                       const fixed_v_t        y,
                                       const fn_t             fn      ) {       // `cordic_full_v`
    msg_assert(cordic != nullptr, "invalid cordic entity");

    // reformat x and y
    const   fixed_v_t   x_in    =   fixed_convert_v((fixed_pt_t){ .format=cordic->io_t, .val=x }, cordic->word_t);
    const   fixed_v_t   y_in    =   fixed_convert_v((fixed_pt_t){ .format=cordic->io_t, .val=y }, cordic->word_t);

    // rotate w already (through +- pi/2) for sin, cos, and tan
    const   fixed_v_t   pi_2    =   to_fixed_v( PI_OVR_2, cordic->word_t );
    const   vec3_t      w_0_pre =   { .alpha=to_fixed_v(0.0, cordic->word_t),
                                      .beta =(0 <= x_in) ? cordic->k_c : cordic->k_c_neg,
                                      .gamma=x_in + ((0 <= x_in) ? -pi_2 : pi_2)          };
    // set initial values
    ctrl_t              ctrl    =   { };
    vec3_t              w       =   { };
    const   fixed_v_t   zero    =   to_fixed_v(0.0, cordic->word_t);
    const   fixed_v_t   one     =   to_fixed_v(1.0, cordic->word_t);
    switch (fn) { case fn_sin:      ctrl         =  (ctrl_t){ .m        =   crclr_t,
                                                              .rtrn     =   beta_t,
                                                              .repass   =   false,
                                                              .vctr     =   false                  };
                                    w            =  w_0_pre;                                            break;
                  case fn_cos:      ctrl         =  (ctrl_t){ .m        =   crclr_t,
                                                              .rtrn     =   alpha_t,
                                                              .repass   =   false,
                                                              .vctr     =   false                  };
                                    w            =  w_0_pre;                                            break;
                  case fn_tan:      ctrl         =  (ctrl_t){ .m        =   crclr_t,
                                                              .rtrn     =   gamma_t,
                                                              .repass   =   true,
                                                              .vctr     =   false                  };
                                    w            =  w_0_pre;                                            break;
                  case fn_mul:      ctrl         =  (ctrl_t){ .m        =   lnr_t,
                                                              .rtrn     =   beta_t,
                                                              .repass   =   false,
                                                              .vctr     =   false                  };
                                    w            =  (vec3_t){ .alpha    =   x_in,
                                                              .beta     =   zero,
                                                              .gamma    =   y_in                   };   break;
                  case fn_sinh:     ctrl         =  (ctrl_t){ .m        =   hprblc_t,
                                                              .rtrn     =   beta_t,
                                                              .repass   =   false,
                                                              .vctr     =   false                  };
                                    w            =  (vec3_t){ .alpha    =   cordic->k_h,
                                                              .beta     =   zero,
                                                              .gamma    =   x_in                   };   break;
                  case fn_cosh:     ctrl         =  (ctrl_t){ .m        =   hprblc_t,
                                                              .rtrn     =   alpha_t,
                                                              .repass   =   false,
                                                              .vctr     =   false                  };
                                    w            =  (vec3_t){ .alpha    =   cordic->k_h,
                                                              .beta     =   zero,
                                                              .gamma    =   x_in                   };   break;
                  case fn_tanh:     ctrl         =  (ctrl_t){ .m        =   hprblc_t,
                                                              .rtrn     =   gamma_t,
                                                              .repass   =   true,
                                                              .vctr     =   false                  };
                                    w            =  (vec3_t){ .alpha    =   cordic->k_h,
                                                              .beta     =   zero,
                                                              .gamma    =   x_in                   };   break;
                  case fn_exp:      ctrl         =  (ctrl_t){ .m        =   hprblc_t,
                                                              .rtrn     =   beta_t,
                                                              .repass   =   false,
                                                              .vctr     =   false                  };
                                    w            =  (vec3_t){ .alpha    =   cordic->k_h,
                                                              .beta     =   cordic->k_h,
                                                              .gamma    =   x_in                   };   break;
                  case fn_div:      ctrl         =  (ctrl_t){ .m        =   lnr_t,
                                                              .rtrn     =   gamma_t,
                                                              .repass   =   false,
                                                              .vctr     =   true                   };
                                    w            =  (vec3_t){ .alpha    =   x_in,
                                                              .beta     =   y_in,
                                                              .gamma    =   zero                   };   break;
                  case fn_atan:     ctrl         =  (ctrl_t){ .m        =   crclr_t,
                                                              .rtrn     =   gamma_t,
                                                              .repass   =   false,
                                                              .vctr     =   true                   };
                                    w            =  (vec3_t){ .alpha    =   one,
                                                              .beta     =   x_in,
                                                              .gamma    =   zero                   };   break;
                  case fn_atanh:    ctrl         =  (ctrl_t){ .m        =   hprblc_t,
                                                              .rtrn     =   gamma_t,
                                                              .repass   =   false,
                                                              .vctr     =   true                   };
                                    w            =  (vec3_t){ .alpha    =   one,
                                                              .beta     =   x_in,
                                                              .gamma    =   zero                   };   break;
                  case fn_ln:       ctrl         =  (ctrl_t){ .m        =   hprblc_t,
                                                              .rtrn     =   sll_gamma_t,
                                                              .repass   =   false,
                                                              .vctr     =   true                   };
                                    w            =  (vec3_t){ .alpha    =   x_in + one,
                                                              . beta    =   x_in - one,
                                                              . gamma   =   zero                   };   break;
                  case fn_sqrt:     ctrl         =  (ctrl_t){ .m        =   hprblc_t,
                                                              .rtrn     =   alpha_t,
                                                              .repass   =   false,
                                                              .vctr     =   true                   };
                                    w            =  (vec3_t){ .alpha    =   x_in + cordic->c_sqrt,
                                                              .beta     =   x_in - cordic->c_sqrt,
                                                              .gamma    =   zero                   };   break;
                  default:          msg_assert(false, "invalid function code");
    }

    // first pass through cordic algorithm
    for (unsigned k = 0; k < cordic->n_max; ++k)        w   =   cordic_stage_(cordic, w, k, ctrl.m, ctrl.vctr, true);

    // determine initial values for second pass
    w   =   pass_2_entry_(w, ctrl);
    // second pass through cordic algorithm
    for (unsigned k = 0; k < cordic->n_lnr; ++k)        w   =   cordic_stage_(cordic, w, k, lnr_t, true, ctrl.repass);

    // take the final value we have and choose the correct output
    fixed_v_t   r_intrnl    =   0;
    switch  (ctrl.rtrn) { case alpha_t:     r_intrnl    =   w.alpha;        break;
                          case beta_t:      r_intrnl    =   w.beta;         break;
                          case gamma_t:     r_intrnl    =   w.gamma;        break;
                          case sll_gamma_t: r_intrnl    =   w.gamma << 1;   break;
                          default:          msg_assert(false, "invalid codric return type");
    }

    // convert output
    return  fixed_convert_v((fixed_pt_t){ .val=r_intrnl, .format=cordic->word_t}, cordic->io_t );
}

/**
 * Full cordic pass; operands outside of allowed range are undefined behavior.
 *
 * @param       cordic          cordic entity (initialize with `new_cordic`)
 * @param       x               calculator operand x input
 * @param       y               calculator operand y input
 * @param       fn              function code
 * @return                      result of operation
 */
[[nodiscard]] fixed_pt_t cordic_full( const cordic_t   *const cordic,
                                      const fixed_pt_t        x, 
                                      const fixed_pt_t        y,
                                      const fn_t              fn      ) {       // `cordic_full`
    msg_assert(cordic != nullptr, "invalid cordic entity");
    msg_assert( x.format.int_bit_n  == cordic->io_t.int_bit_n && x.format.frac_bit_n == cordic->io_t.frac_bit_n,
                "mismatching x format"                                                                           );
    msg_assert( y.format.int_bit_n  == cordic->io_t.int_bit_n && y.format.frac_bit_n == cordic->io_t.frac_bit_n,
                "mismatching y format"                                                                           );

    // format output
    return  (fixed_pt_t){ .format=cordic->io_t, cordic_full_v(cordic, x.val, y.val, fn) };
}
