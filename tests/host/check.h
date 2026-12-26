/*
 * DualKey - check.h
 * Origin: own.
 * Purpose: minimal assert-style test helpers for host tests (proposal 9.1).
 *          Unlike assert(), a failed CHECK reports and continues, and the test
 *          binary returns non-zero if any check failed (for ctest / CI).
 */
#ifndef DUALKEY_CHECK_H
#define DUALKEY_CHECK_H

#include <stdio.h>
#include <string.h>

static int check_failures;
static int check_count;

#define CHECK(expr)                                                              \
    do {                                                                         \
        check_count++;                                                           \
        if (!(expr)) {                                                           \
            check_failures++;                                                    \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #expr); \
        }                                                                        \
    } while (0)

#define CHECK_STREQ(a, b)                                                        \
    do {                                                                         \
        check_count++;                                                           \
        if (strcmp((a), (b)) != 0) {                                             \
            check_failures++;                                                    \
            fprintf(stderr, "%s:%d: CHECK_STREQ failed:\n  got:  \"%s\"\n  want: \"%s\"\n", \
                    __FILE__, __LINE__, (a), (b));                               \
        }                                                                        \
    } while (0)

#define RUN(test_fn)                                                             \
    do {                                                                         \
        test_fn();                                                               \
    } while (0)

#define CHECK_DONE()                                                             \
    (printf("%s: %d checks, %d failed\n", __FILE__, check_count, check_failures), \
     (check_failures == 0) ? 0 : 1)

#endif /* DUALKEY_CHECK_H */
