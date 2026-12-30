/**
 * inc/diagnostics.h
 * Diagnostic reporting macro expansions.
 *
 * Add the following to your compilation flags to adjust diagnistics.
 * -DNDIAGNOSTIC_ANSI           Turn off ansi coloring for all diagnostics.
 * -DNDIAGNOSTIC_DEBUG          Turn off bounds and range checks for diagnostics.
 * -DNDIAGNOSTIC_MEMORY         Turn off memory allocation diagnostics.
 * -DNDIAGNOSTIC_ABORT          Turn off abort on diagnostic failures.
 */

#ifndef DIAGNOSTIC_REPORTING_H_
#define DIAGNOSTIC_REPORTING_H_

#include    <stdlib.h>
#include    <stdarg.h>

/*-DIAGNOSTIC-COLORS--------------------------------------------------------------------------------------------------*/

#ifndef NDIAGNOSTIC_ANSI
/* Ansi colors for diagnostics on. */

#ifndef NDIAGNOSTIC_ABORT
#define                 DIAG_COLOR              "\x1b[31m"                      // diagnostic warning color (error)
#else   /* NDIAGNOSTIC_ABORT */
#define                 DIAG_COLOR              "\x1b[33m"                      // diagnostic warning color (warn)
#endif  /* NDIAGNOSTIC_ABORT */
#define                 DIAG_COLOR_DIM          "\x1b[2m"                       // diagnostic dim color
#define                 DIAG_UNDRLN             "\x1b[4m"                       // diagnostic underline
#define                 DIAG_COLOR_RESET        "\x1b[0m"                       // diagnostic reset color

#else   /* NDIAGNOSTIC_ANSI */
/* Ansi colors for diagnostics off. */

#define                 DIAG_COLOR              ""                              // diagnostic warning color (off)
#define                 DIAG_COLOR_DIM          ""                              // diagnostic dim color (off)
#define                 DIAG_UNDRLN             ""                              // diagnostic underline (off)
#define                 DIAG_COLOR_RESET        ""                              // diagnostic reset color (off)

#endif  /* NDIAGNOSTIC_ANSI */

#define                 DIAG_STR                "debug"                         // diagnostic message string
#define                 DIAG_INDENT             "                   "           // diagnostic message string
#define                 DIAG_DELIM              " " DIAG_COLOR_DIM "|"                                                 \
                                                DIAG_COLOR_RESET " "            // diagnostic message delimiter
#define                 DIAG_MSG_START          DIAG_COLOR_RESET DIAG_UNDRLN DIAG_STR DIAG_COLOR_RESET " "             \
                                                DIAG_COLOR_DIM       "-"                                               \
                                                DIAG_COLOR_RESET     " "        // diagnostic message start
#define                 DIAG_LN_START           DIAG_INDENT DIAG_DELIM          // diagnostic line start

/*-ABORT-DIAGNOSTICS--------------------------------------------------------------------------------------------------*/

#ifndef NDIAGNOSTIC_ABORT
/* Diagnostic aborting on. */

#include    <stdio.h>
#define diag_abort_()       ( fputs(DIAG_MSG_START DIAG_COLOR "abort" DIAG_COLOR_RESET "\n", stderr ), abort() )

#else   /* NDIAGNOSTIC_ABORT */
/* Diagnostic aborting off. */

#define diag_abort_()       ((void)(0))

#endif  /* NDIAGNOSTIC_ABORT */

/*-ASSERTION-DIAGNOSTICS----------------------------------------------------------------------------------------------*/

#ifndef NDIAGNOSTIC_DEBUG
/* Diagnostic error report on. */

#include    <stdio.h>

#define DIAG_STR_INDR_(x)   #x
#define DIAG_STR_(x)        DIAG_STR_INDR_(x)

/**
 * Diagnostic error report (non-aborted).
 *
 * @param       expr            expression to check
 */
#define diag_assert(expr) (                                                                                            \
        (expr) ? (void)0 : ( (void)fputs( DIAG_MSG_START DIAG_COLOR "failed assertion" DIAG_COLOR_RESET                \
                                          " [ " __FILE__ "::" DIAG_STR_(__LINE__) " ] : "                              \
                                          DIAG_COLOR_DIM #expr DIAG_COLOR_RESET "\n", stderr            ),             \
                             diag_abort_()                                                                 )           \
        )

#else   /* NDIAGNOSTIC_DEBUG */
/* Diagnostic error report off. */

#define diag_assert(expr)           ((void)0)

#endif  /* NDIAGNOSTIC_DEBUG */

/*-MEMORY-DIAGNOSTICS-------------------------------------------------------------------------------------------------*/

#ifndef NDIAGNOSTIC_MEMORY
/* Memory allocation OOM checkers on. */

#include    <stddef.h>
#include    <stdio.h>
#include    <errno.h>

#define MEM_STR_INDR_(x)    #x
#define MEM_STR_(x)         MEM_STR_INDR_(x)

/**
 * Malloc wrapper that should have the diagnostic information arguments expanded by a preprocessor macro
 * (`diag_malloc`).
 * Calls can be non-aborted, so program execution will continue upon a malloc failure if allowed.
 *
 * @param       size            allocation size
 * @param       what            what is being allocated
 * @param       line            allocation call line
 * @param       file            allocation call file
 * @return                      allocation memory pointer
 */
[[maybe_unused]] [[nodiscard]]
static void *diag_mllc_( const size_t size, const char *const what,
                         const size_t line, const char *const file  ) {         // malloc with diagnostics
    diag_assert(size != 0);

    errno               =   0;
    void    *const  ret =   malloc(size);
    if (ret == nullptr) {
        // allocation failure
        fprintf(stderr, DIAG_MSG_START DIAG_COLOR "failed malloc" DIAG_COLOR_RESET " [ %s::%zu ]\n"
                        DIAG_LN_START "%s " DIAG_COLOR_DIM "[ %zuB - errno %d ]" DIAG_COLOR_RESET "\n",
                        file, line, what, size, errno                                                   );
        diag_abort_();
    }
    return  ret;
}

/**
 * Calloc wrapper that should have the diagnostic information arguments expanded by a preprocessor macro
 * (`diag_calloc`).
 * Calls can be non-aborted, so program execution will continue upon a calloc failure if allowed.
 *
 * @param       count           number of items being allocated
 * @param       count_s         string of number of items being allocated
 * @param       size            item size
 * @param       size_s          string of item size
 * @param       what            what is being allocated
 * @param       line            allocation call line
 * @param       file            allocation call file
 * @return                      allocation memory pointer
 */
[[maybe_unused]] [[nodiscard]]
static void *diag_cllc_( const size_t        count,
                         const char   *const count_s,
                         const size_t        size,
                         const char   *const size_s,
                         const size_t        line,
                         const char   *const file   ) {                         // calloc with diagnostics
    diag_assert(count != 0);
    diag_assert(size != 0);

    errno               =   0;
    void    *const  ret =   calloc(count, size);
    if (ret == nullptr) {
        // allocation failure
        fprintf(stderr, DIAG_MSG_START DIAG_COLOR "failed calloc" DIAG_COLOR_RESET " [ %s::%zu ]\n"
                        DIAG_LN_START "%s of %s " DIAG_COLOR_DIM "[ %zuB - errno %d ]" DIAG_COLOR_RESET "\n",
                        file, line, count_s, size_s, count * size, errno                                      );
        diag_abort_();
    }
    return  ret;
}

/**
 * Realloc wrapper that should have the diagnostic information arguments expanded by a preprocessor macro
 * (`diag_realloc`).
 * Calls can be non-aborted, so program execution will continue upon a realloc failure if allowed, and return whatever
 * `ptr` is.
 *
 * @param       ptr             reallocated memory pointer
 * @param       ptrs            reallocated memory pointer string
 * @param       size            allocation size
 * @param       what            what is being allocated
 * @param       line            allocation call line
 * @param       file            allocation call file
 * @return                      allocation memory pointer
 */
[[maybe_unused]] [[nodiscard]]
static void *diag_ralc_( void  *const ptr,  const char *const ptrs,
                         const size_t size, const char *const what,
                         const size_t line, const char *const file  ) {         // realloc with diagnostics
    diag_assert(ptr != nullptr);
    diag_assert(size != 0);

    errno               =   0;
    void    *const  ret =   realloc(ptr, size);
    if (ret == nullptr) {
        // allocation failure
        fprintf(stderr, DIAG_MSG_START DIAG_COLOR "failed realloc" DIAG_COLOR_RESET " [ %s::%zu ] : \n"
                        DIAG_LN_START "%s to %s " DIAG_COLOR_DIM "[ %zuB - errno %d ]" DIAG_COLOR_RESET "\n",
                        file, line, ptrs, what, size, errno                                                   );
        diag_abort_();
        return  ptr;
    }
    return  ret;
}

/**
 * Non-aborting assertion for condition checking; exits with exit code 1 on failure.
 *
 * @param       cond            condition to check
 * @param       fmt             message format
 * @param       args            variadic args
 */
[[maybe_unused]]
static void msg_assert(const bool cond, const char *const fmt, ...) {           // message diagonstic asserting
    if (cond)               return;

    // va start
    va_list     args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    fputs(DIAG_COLOR_RESET "\n", stderr);

    // va end and exit
    va_end(args);
    fputs(DIAG_MSG_START DIAG_COLOR "exit 1" DIAG_COLOR_RESET "\n", stderr);
    exit(1);
}

#define diag_malloc(size)           (diag_mllc_(size, #size, __LINE__, __FILE__))
#define diag_realloc(ptr, size)     (diag_ralc_(ptr, #ptr, size, #size, __LINE__, __FILE__))
#define diag_calloc(count, size)    (diag_cllc_(count, #count, size, #size, __LINE__, __FILE__))

#else   /* NDIAGNOSTIC_MEMORY */
/* Memory allocation OOM checkers off. */

#define diag_malloc(size)           (malloc(size))
#define diag_realloc(ptr, size)     (realloc(ptr, size))
#define diag_calloc(count, size)    (calloc(count, size))

#endif  /* NDIAGNOSTIC_MEMORY */

#endif  /* DIAGNOSTIC_REPORTING_H_ */
