#ifndef TESTAROS_H
#define TESTAROS_H

#if defined(__GNUC__) || defined(__clang__)
#  define TR_PRINTF(fmt_index, arg_index) \
       __attribute__((format(printf, fmt_index, arg_index)))
#else
#  define TR_PRINTF(fmt_index, arg_index)
#endif

#include <stdbool.h>
#include <setjmp.h>

typedef enum { TR_OK = 0, TR_FAIL, TR_SKIP, TR_ERROR } TrResult;

typedef TrResult (*TrTestFunc)(void);
typedef void (*TrFixtureFunc)(void);

typedef struct {
    unsigned int total;
    unsigned int passed;
    unsigned int failed;
    unsigned int skipped;
    unsigned int errored;
} TrReport;

typedef enum {
    TR_TEST_OPTION_NONE = 0,
    TR_TEST_OPTION_SKIP = 1u << 0 /* saltar sin ejecutar la prueba ni sus fixtures */
} TrTestOptions;

typedef struct {
    TrReport report;
    jmp_buf     jump;
    TrResult pending_result;
    const char* current_test;
} TrRunner;

typedef struct {
    const char* name;
    TrTestFunc test;
    TrFixtureFunc setup;
    TrFixtureFunc teardown;
    TrTestOptions  options;
} TrTest;

typedef struct TrSuite {
    const char* prefix;
    const TrTest* tests;                 /* termina con test == NULL */
    const struct TrSuite* const* suites; /* termina con puntero NULL */
    unsigned int iterations;
} TrSuite;

int tr_run_suites(const TrSuite* suite, int argc, char** argv);

void tr_runner_init(TrRunner* runner);

void tr_count_result(TrReport* report, TrResult result);
int tr_report_status(const TrReport* report); /* 0 = ok, 1 = hubo fallos */

TR_PRINTF(3, 4) void tr_fail_at(const char* file, int line, const char* fmt, ...);

#define ASSERT_TRUE(expression)                                             \
    do {                                                                    \
        if (!(expression)) {                                                \
            tr_fail_at(__FILE__, __LINE__, "se esperaba que %s fuese true", \
                       #expression);                                        \
        }                                                                   \
    } while (0)

#define ASSERT_FALSE(expression)                                             \
    do {                                                                     \
        if (expression) {                                                    \
            tr_fail_at(__FILE__, __LINE__, "se esperaba que %s fuese false", \
                       #expression);                                         \
        }                                                                    \
    } while (0)

#define ASSERT_GT_FLOAT(tr_greater, tr_reference)                           \
    do {                                                                    \
        float exp = (tr_greater);                                           \
        float act = (tr_reference);                                         \
        if (exp <= act) {                                                   \
            tr_fail_at(__FILE__, __LINE__, "Se esperaba que %f > %f", \
                       exp, act);                                           \
        }                                                                   \
    } while (0)

#define ASSERT_EQ_INT(tr_expected, tr_actual)                               \
    do {                                                                    \
        int exp = (tr_expected);                                            \
        int act = (tr_actual);                                              \
        if (exp != act) {                                                   \
            tr_fail_at(__FILE__, __LINE__, "Se esperaba %d y se obtuvo %d", \
                       exp, act);                                           \
        }                                                                   \
    } while (0)

#define ASSERT_EQ_INT_MSG(tr_expected, tr_actual, fmt, ...)                 \
    do {                                                                    \
        int exp = (tr_expected);                                            \
        int act = (tr_actual);                                              \
        if (exp != act) {                                                   \
            tr_fail_at(__FILE__, __LINE__, fmt, __VA_ARGS__);               \
        }                                                                   \
    } while (0)

#endif  // TESTAROS_H
