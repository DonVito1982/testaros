#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "testaros.h"
#include "testaros_portability.h"

#define MAX_NAME_LENGTH 256

#if defined(_WIN32)
#  include <io.h>
#  include <stdio.h>
#  define TR_ISATTY_STDOUT() (_isatty(_fileno(stdout)) != 0)
#else
#  include <unistd.h>
#  define TR_ISATTY_STDOUT() (isatty(STDOUT_FILENO) != 0)
#endif

static bool use_color(void) {
    bool result = true;
    if (getenv("NO_COLOR") != NULL || !TR_ISATTY_STDOUT()) {
        result = false;
    }
    return result;
}

static inline char* set_red(void) {
    return use_color() ? "\033[1;31m" : "";
}

static inline char* set_yellow(void) {
    return use_color() ? "\033[1;33m" : "";
}

static inline char* set_green(void) {
    return use_color() ? "\033[1;32m" : "";
}

static inline char* reset_color(void) {
    return use_color() ? "\033[0m" : "";
}

static TR_THREAD_LOCAL TrRunner* tr_current;
// static TrReport tr_report = {0, 0, 0, 0, 0};

void tr_runner_init(TrRunner* runner) {
    tr_current = runner;
    tr_current->report = (TrReport){0};
    tr_current->current_test = NULL;
}

void tr_skip_at(const char* file, int line, const char* reason) {
    printf("\n  %s%s. %s:%d%s\n", set_yellow(), reason, file, line, reset_color());
}

void tr_fail_at(const char* file, int line, const char* fmt, ...) {
    printf("\n  %sFallo en %s:%d%s. ", set_red(), file, line, reset_color());
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

int tr_report_status(const TrReport* report) {
    return (report->failed > 0 || report->errored > 0);
}

void tr_report_print(const TrReport* report, const char* suiteName) {
    printf("%s Total: %u, ", suiteName, report->total);
    printf("%sPasadas%s: %u", set_green(), reset_color(),report->passed);
    if (report->failed != 0) {
        printf(", %sFalladas%s: %u", set_red(), reset_color(), report->failed);
    }
    if (report->errored != 0) {
        printf(", %sErrores de prueba%s: %u", set_red(), reset_color(), report->errored);
    }
    if (report->skipped != 0) {
        printf(", %sSaltadas%s: %u.", set_yellow(), reset_color(), report->skipped);
    }
    printf("\n");
}

void tr_count_result(TrReport* report, TrResult result) {
    report->total++;
    switch (result) {
        case TR_OK:
            report->passed++;
            break;
        case TR_SKIP:
            report->skipped++;
            break;
        case TR_FAIL:
            report->failed++;
            break;
        case TR_ERROR:
            report->errored++;
            break; /* provisional */
        default:
            report->failed++;
            break; /* defensivo */
    }
}

static bool is_name_valid(char* destination, const char* prefix,
                          const char* name, size_t cap, const char* format) {
    unsigned j = snprintf(destination, cap, format, prefix, name);
    return (j < cap);
}

static void filter_single_test(const TrTest* test, char* prefix,
        const char* filter, bool* valid_name, bool* passed_filter) {
    char* full_name = malloc(strlen(prefix) + strlen(test->name) + 2);
    if (full_name != NULL) {
        strcpy(full_name, prefix);
        strcat(full_name, test->name);
        *valid_name = true;
    } else {
        *valid_name = false;
    }
    *passed_filter = (*valid_name && (filter == NULL || strstr(full_name, filter) != NULL));
    free(full_name);
}

static void tr_run_test(TrRunner* runner, const TrTest* test, char* prefix,
                        const char* filter) {
    bool valid_name, passed_filter;
    filter_single_test(test, prefix, filter, &valid_name, &passed_filter);
    if (!valid_name) {
        tr_count_result(&(runner->report), TR_ERROR);
        return;
    }
    if (passed_filter) {
        TrResult result;

        tr_current = runner;
        runner->current_test = test->name;

        if (test->setup) test->setup();

        printf("Ejecutando... %s%s", prefix, test->name);
        result = test->test(); /* en Fase 3: if (setjmp(...) == 0) result =
                                  test(); */
        if (result == TR_OK) printf("   %sOK%s\n", set_green(), reset_color());

        tr_count_result(&runner->report, result);

        if (test->teardown) test->teardown(); /* debe ejecutarse pase o falle */

        tr_current = NULL;
    }
}

static bool display_test(const TrTest* test, char* prefix,
                         const char* filter) {
    bool valid_name, passed_filter;
    filter_single_test(test, prefix, filter, &valid_name, &passed_filter);
    if (!valid_name) return false;
    if (passed_filter) printf("%s%s\n", prefix, test->name);

    return true;
}

void reportDiff(TrReport* earlyReport, TrReport* lateReport) {
    earlyReport->total = lateReport->total - earlyReport->total;
    earlyReport->failed = lateReport->failed - earlyReport->failed;
    earlyReport->errored = lateReport->errored - earlyReport->errored;
    earlyReport->skipped = lateReport->skipped - earlyReport->skipped;
    earlyReport->passed = lateReport->passed - earlyReport->passed;
}

static bool run_suite(TrRunner* runner, const TrSuite* suite, char* prefix,
                      const char* filter) {
    char compound_prefix[MAX_NAME_LENGTH];
    TrReport suiteReport = runner->report;
    int result = true;
    bool valid =
        is_name_valid(compound_prefix, prefix, suite->prefix, MAX_NAME_LENGTH, "%s%s/");
    if (!valid) {
        fprintf(stderr, "Testaros. nombre muy largo: %s%s/\n", prefix, suite->prefix);
        return false;
    }
    unsigned iterations = suite->iterations == 0 ? 1 : suite->iterations;
    for (unsigned i = 0; i < iterations; ++i) {
        for (const TrTest* some_test = suite->tests;
             some_test != NULL && some_test->test != NULL; ++some_test) {
            tr_run_test(runner, some_test, compound_prefix, filter);
        }
    }
    reportDiff(&suiteReport, &(runner->report));
    if (suiteReport.total != 0) {
        tr_report_print(&suiteReport, compound_prefix);
    }
    for (const TrSuite* const* child = suite->suites;
         child != NULL && *child != NULL; ++child) {
        result = result && run_suite(runner, *child, compound_prefix, filter);
    }
    return result;
}

static bool list_names(const TrSuite* suite, const char* prefix,
                       const char* filter) {
    char compound_prefix[MAX_NAME_LENGTH];
    bool valid =
        is_name_valid(compound_prefix, prefix, suite->prefix, MAX_NAME_LENGTH, "%s%s/");
    bool result = true;
    if (!valid) {
        fprintf(stderr, "Testaros. nombre muy largo: %s%s/\n", prefix, suite->prefix);
        return false;
    }
    for (const TrTest* test_arrangement = suite->tests;
         test_arrangement != NULL && test_arrangement->test != NULL; ++test_arrangement) {
        result = result && display_test(test_arrangement, compound_prefix, filter);
    }
    for (const TrSuite* const* child = suite->suites;
         child != NULL && *child != NULL; ++child) {
        result = result && list_names(*child, compound_prefix, filter);
    }
    return result;
}

static void print_help(void) {
    printf("Ayuda de testaros:\n\n");
    printf("--help            Muestra este mensaje\n");
    printf("--list            Muestra las pruebas disponibles\n");
    printf(
        "--filter <filter> Ejecuta las pruebas cuyo nombre contenga a "
        "<filter>\n");
}

int tr_run_suites(const TrSuite* suite, int argc, char** argv) {
    const char* filter = NULL;
    bool name_listing = false;
    int arg_index = 1;
    if (argc > 1 &&
        (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        print_help();
        return 0;
    }
    while (arg_index < argc) {
        if (strcmp(argv[arg_index], "--list") == 0) {
            name_listing = true;
            arg_index++;
        } else if (strcmp(argv[arg_index], "--filter") == 0) {
            arg_index++;
            if (arg_index == argc) {
                fprintf(stderr, "Falta argumento de filtro\n");
                return 1;
            }
            filter = argv[arg_index];
            arg_index++;
        } else {
            fprintf(stderr, "Argumento no reconocido\n");
            return 1;
        }
    }
    int result = 0;
    bool suite_result;
    if (name_listing) {
        suite_result = list_names(suite, "", filter);
        if (!suite_result) result = 1;
    } else {
        TrRunner runner;
        tr_runner_init(&runner);
        suite_result = run_suite(&runner, suite, "", filter);
        tr_report_print(&(runner.report), "Todas las suites.");

        if (suite_result) {
            result = tr_report_status(&(runner.report));
        } else {
            result = 1;
        }
    }
    tr_current = NULL;
    return result;
}
