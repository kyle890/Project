/* test_converter.c - all the tests for converter.c in ONE file.
 *
 * THIS IS THE MAC / LINUX / WSL VERSION.
 *
 * How to run (from the project folder):
 *     gcc -Wall -o test_converter test_converter.c
 *     ./test_converter
 * or simply:   ./test.sh
 *
 * Every test uses the SAME example, 100 EUR -> USD = 110.00, so that only one thing
 * changes from test to test: WHAT is being tested and WHY. The test types answer
 * three different questions. Read them in this order:
 *
 *   1. SIZE       How much is tested at once?
 *                 unit -> integration -> system -> end to end
 *   2. TIMING     When do I run the test?
 *                 smoke (first, broad and shallow) -> sanity (after one change, narrow and quick)
 *                 -> regression (after every change, broad)
 *   3. VIEWPOINT  What, or whose need, is checked?
 *                 acceptance (the user's need), UI (what the person sees),
 *                 API (the contract with other programs), validation (the input rules)
 *   and, separate from all of these: NON-FUNCTIONAL tests check HOW WELL it works
 *   (here: security and performance).
 *
 * The output starts with TIMING because the smoke test builds the program and must run first.
 *
 * Every line of the output starts with PASS, FAIL or SKIP and the type in [ ].
 * The integration, system and API tests need Docker and the website (python3 server.py).
 * If they are not available the test is SKIPPED, not failed.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>     /* access() */
#include <sys/wait.h>   /* WIFEXITED, WEXITSTATUS */

/* For the UNIT tests we need to call find_currency() and convert() from converter.c.
   #include "converter.c" copies the whole file here, so we can call them.
   But converter.c has a main() and this file needs its own, and a program can only have one.
   So we rename the main of converter.c to converter_main, and then give the name main back. */
#define main converter_main
#include "converter.c"
#undef main

/* The one example used by every test: 100 EUR -> USD, and exactly what the program prints for it */
#define EXAMPLE_INPUT  "100 EUR USD"
#define EXAMPLE_OUTPUT "{\"amount\":100.00,\"from\":\"EUR\",\"to\":\"USD\",\"rate\":1.1000,\"result\":110.00}\n"

/* ---------------------------------------------------------------
   Helpers (you do not need to understand these to read the tests)
   --------------------------------------------------------------- */
static int passed = 0, failed = 0, skipped = 0;

/* Prints a banner for a family of tests, and a heading for each type with its question */
static void family(const char *title) {
    printf("\n==================== %s ====================\n", title);
}
static void heading(const char *name, const char *question) {
    printf("\n-- %s: %s\n", name, question);
}

/* Prints one result line: PASS [type] name */
static void report(const char *type, const char *name, int ok, const char *detail) {
    if (ok) {
        printf("PASS [%s] %s\n", type, name);
        passed++;
    } else {
        printf("FAIL [%s] %s -> %s\n", type, name, detail);
        failed++;
    }
}

static void skip(const char *type, const char *name, const char *why) {
    printf("SKIP [%s] %s (%s)\n", type, name, why);
    skipped++;
}

/* check: is this true? */
static void check(const char *type, const char *name, int ok) {
    report(type, name, ok, "the condition is false");
}

/* check_code: two exit codes must be equal */
static void check_code(const char *type, const char *name, int got, int expected) {
    char detail[100];
    snprintf(detail, sizeof detail, "exit code %d, expected %d", got, expected);
    report(type, name, got == expected, detail);
}

/* check_text: two texts must be exactly equal */
static void check_text(const char *type, const char *name, const char *got, const char *expected) {
    char detail[700];
    snprintf(detail, sizeof detail, "got '%s', expected '%s'", got, expected);
    for (char *c = detail; *c; c++) {   /* show a new line as a space, so the message fits on one line */
        if (*c == '\n') *c = ' ';
    }
    report(type, name, strcmp(got, expected) == 0, detail);
}

/* near: are two decimal numbers equal, give or take a tiny rounding error? */
static int near(double a, double b) {
    double difference = a - b;
    if (difference < 0) difference = -difference;
    return difference < 0.001;
}

/* run: runs a command like in a terminal.
   It saves what the command printed (text and errors) in "out" and returns its exit code. */
static int run(const char *command, char *out, size_t size) {
    char full[2600];
    snprintf(full, sizeof full, "%s 2>&1", command);   /* 2>&1 = also catch the error messages */
    FILE *p = popen(full, "r");
    size_t n = p ? fread(out, 1, size - 1, p) : 0;
    out[n] = '\0';
    if (p == NULL) return -1;
    int status = pclose(p);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;   /* -1 = the program crashed */
}

/* run_converter: runs our compiled program and types one line into it,
   for example run_converter("100 EUR USD", out, sizeof out).
   The single quotes make the shell treat the text as plain text, never as a command. */
static int run_converter(const char *input, char *out, size_t size) {
    char command[2400];
    snprintf(command, sizeof command, "printf '%%s\\n' '%s' | ./converter_test", input);
    return run(command, out, size);
}

/* website: asks the running website (server.py) for a path, like a browser would.
   With with_headers = 1 the reply also includes its headers (like Content-Type).
   Returns 0 if the website answered. */
static int website(const char *path, int with_headers, char *out, size_t size) {
    char command[400];
    snprintf(command, sizeof command, "curl -s %s 'http://localhost:8000%s'",
             with_headers ? "-i" : "", path);
    return run(command, out, size);
}

/* now: the time in seconds (used to measure speed) */
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

/* file_exists: is there a file with this name? */
static int file_exists(const char *name) {
    return access(name, F_OK) == 0;
}

/* ===============================================================
   1. SIZE: how much is tested at once?
   =============================================================== */

/* UNIT: the smallest size. One function, on its own, called directly from C.
   100 EUR -> USD needs two steps: find the currencies in the table, then convert. */
static void test_unit(void) {
    heading("UNIT", "Does ONE small function work on its own?");
    const char *type = "unit";
    check(type, "find_currency finds EUR at position 0", find_currency("EUR") == 0);
    check(type, "find_currency finds USD at position 1", find_currency("USD") == 1);
    check(type, "find_currency returns -1 for XYZ, it is not in the table", find_currency("XYZ") == -1);
    check(type, "convert turns 100 EUR into 110 USD", near(convert(100, 0, 1), 110));
    check(type, "convert turns 110 USD back into 100 EUR", near(convert(110, 1, 0), 100));
}

/* INTEGRATION: two pieces joined. The Docker image carries the program inside it.
   Does the container print exactly what the program prints? */
static void test_integration(void) {
    heading("INTEGRATION", "Do TWO pieces work together? (the Docker image + the program)");
    const char *type = "integration";
    const char *name = "the container prints the same as the program for 100 EUR -> USD";
    char out[400], native[400], container[400];
    if (run("docker image inspect currency-converter:latest > /dev/null", out, sizeof out) != 0) {
        skip(type, name, "image currency-converter:latest not found: run docker build -t currency-converter:latest .");
        return;
    }
    run_converter(EXAMPLE_INPUT, native, sizeof native);
    run("printf '%s\\n' '" EXAMPLE_INPUT "' | docker run --rm -i currency-converter:latest /app/converter",
        container, sizeof container);
    check_text(type, name, container, native);
}

/* SYSTEM: the whole finished application (website -> server.py -> program),
   checked against the requirements that were written down BEFORE building it:
      R1: the user can convert an amount from one currency to another.
      R2: bad input gives a clear error.
   The developers decide if the system meets the requirements. */
static void test_system(void) {
    heading("SYSTEM", "Does the WHOLE application meet the written requirements?");
    const char *type = "system";
    char out[400];
    if (website("/api/convert?amount=100&from=EUR&to=USD", 0, out, sizeof out) != 0) {
        skip(type, "R1 and R2", "needs curl and the website: python3 server.py");
        return;
    }
    check(type, "R1: the user can convert 100 EUR and gets 110 USD", strstr(out, "\"result\": 110.0") != NULL);
    website("/api/convert?amount=100&from=EUR&to=XYZ", 0, out, sizeof out);
    check(type, "R2: bad input (currency XYZ) gives a clear error", strstr(out, "unknown currency") != NULL);
}

/* END TO END: the same whole application, but from the point of view of a PERSON doing
   the task they came for, from the first click to the answer, in a real browser.
   A C program cannot click, so this is a MANUAL test: you do it, with your own eyes. */
static void test_end_to_end(void) {
    heading("END TO END", "Can a PERSON do the whole task, from the first click to the answer?");
    skip("end-to-end", "open the page, press Convert with 100 EUR -> USD, read 100.00 EUR = 110.00 USD",
         "manual: start python3 server.py and open http://localhost:8000 in a browser");
}

/* ===============================================================
   2. TIMING: when do I run the test?
   =============================================================== */

/* SMOKE: broad and shallow. The first thing you run, on every build.
   If smoke fails there is no point in running anything else. */
static void test_smoke(int build_code, const char *build_output) {
    heading("SMOKE", "Does it even start? (broad and shallow: run this FIRST)");
    const char *type = "smoke";
    char out[400];
    /* -Wall -Wextra ask the compiler to warn about suspicious code. No output = no warnings. */
    check(type, "converter.c compiles without warnings", build_code == 0 && build_output[0] == '\0');
    check_code(type, "the program starts and exits with 0 for 100 EUR -> USD",
               run_converter(EXAMPLE_INPUT, out, sizeof out), 0);
}

/* SANITY: narrow and quick. You changed ONE thing: did that change work?
   The change we check here: the rate is applied the wrong way round in convert().
   Dividing by the rate instead of multiplying gives 100 / 1.10 = 90.91 instead of 110.00. */
static void test_sanity(void) {
    heading("SANITY", "Did my ONE change work? (narrow and quick: run it right after the change)");
    const char *type = "sanity";
    char out[400];
    run_converter(EXAMPLE_INPUT, out, sizeof out);
    check_text(type, "after the change, 100 EUR -> USD is 110.00 and not 90.91", out, EXAMPLE_OUTPUT);
}

/* REGRESSION: broad. Everything that worked before must still work.
   Run the whole table after EVERY change, even a change in a different place. */
static void test_regression(void) {
    heading("REGRESSION", "Did my change break anything that worked BEFORE? (broad: run after EVERY change)");
    const char *type = "regression";
    char out[400], name[100];

    /* a table: the input line, and the exact text we expect */
    struct { const char *input, *expected; } known[] = {
        {"100 EUR USD", EXAMPLE_OUTPUT},
        {"110 USD EUR", "{\"amount\":110.00,\"from\":\"USD\",\"to\":\"EUR\",\"rate\":0.9091,\"result\":100.00}\n"},
        {"100 EUR JPY", "{\"amount\":100.00,\"from\":\"EUR\",\"to\":\"JPY\",\"rate\":160.0000,\"result\":16000.00}\n"},
        {"50 GBP GBP",  "{\"amount\":50.00,\"from\":\"GBP\",\"to\":\"GBP\",\"rate\":1.0000,\"result\":50.00}\n"},   /* same currency: nothing changes */
        {"0 EUR JPY",   "{\"amount\":0.00,\"from\":\"EUR\",\"to\":\"JPY\",\"rate\":160.0000,\"result\":0.00}\n"},   /* zero stays zero */
    };
    for (size_t i = 0; i < sizeof known / sizeof known[0]; i++) {
        run_converter(known[i].input, out, sizeof out);
        snprintf(name, sizeof name, "%s still gives the right answer", known[i].input);
        check_text(type, name, out, known[i].expected);
    }
}

/* ===============================================================
   3. VIEWPOINT: what, or whose need, is checked?
   =============================================================== */

/* ACCEPTANCE: does it give the USER what they need? Written as user stories.
   The user (or customer) decides if it is accepted, not the developer.
      Story A: "As a traveller, I type 100 EUR USD and get my answer."
      Story B: "As a traveller, when I type something wrong, I am told what to fix." */
static void test_acceptance(void) {
    heading("ACCEPTANCE", "Does it give the USER what they need? (the user decides, not the developer)");
    const char *type = "acceptance";
    char out[400], unknown[400], format[400];
    run_converter(EXAMPLE_INPUT, out, sizeof out);
    check(type, "story A: typing 100 EUR USD gives the answer 110.00", strstr(out, "\"result\":110.00") != NULL);

    run_converter("100 EUR XYZ", unknown, sizeof unknown);
    run_converter("abc EUR USD", format, sizeof format);
    check(type, "story B: a wrong input tells the traveller what to fix",
          strstr(unknown, "unknown currency") != NULL && strstr(format, "input must look like") != NULL);
}

/* UI (user interface): what the person SEES and TYPES. This program has two screens:
   the line typed in the terminal, and the web page. (Clicking the page needs a browser.) */
static void test_ui(void) {
    heading("UI", "Is what the person SEES and TYPES clear?");
    const char *type = "ui";
    char out[400];
    run_converter("100 EUR", out, sizeof out);     /* the currency to convert to is missing */
    check(type, "a wrong line shows an example of the right format: 100 EUR USD",
          strstr(out, "100 EUR USD") != NULL);
    check(type, "the web page has an Amount box, From and To lists and a Convert button",
          run("grep -q 'id=\"amount\"' index.html && grep -q 'id=\"from\"' index.html "
              "&& grep -q 'id=\"to\"' index.html && grep -q 'id=\"convert\"' index.html", out, sizeof out) == 0);
}

/* API: the contract between our server and the programs that use it (our web page, or any
   other program). The contract: GET /api/convert?amount=..&from=..&to=.. answers with JSON,
   {"amount", "from", "to", "rate", "result"}, or {"error": "text"} when something is wrong.
   If the shape changes, the web page breaks. */
static void test_api(void) {
    heading("API", "Does the endpoint keep its CONTRACT? (other programs depend on it)");
    const char *type = "api";
    char out[600];
    if (website("/api/convert?amount=100&from=EUR&to=USD", 1, out, sizeof out) != 0) {
        skip(type, "the JSON contract", "needs curl and the website: python3 server.py");
        return;
    }
    check(type, "the reply is JSON (Content-Type: application/json)", strstr(out, "application/json") != NULL);
    check(type, "a good reply has amount, from, to, rate and result",
          strstr(out, "\"amount\": 100.0") != NULL && strstr(out, "\"from\": \"EUR\"") != NULL &&
          strstr(out, "\"to\": \"USD\"") != NULL && strstr(out, "\"rate\": 1.1") != NULL &&
          strstr(out, "\"result\": 110.0") != NULL);
    website("/api/convert?amount=abc&from=EUR&to=USD", 1, out, sizeof out);
    check(type, "an error reply has the same kind of shape: status 400 and {\"error\": ...}",
          strstr(out, "400") != NULL && strstr(out, "{\"error\": \"") != NULL);
}

/* VALIDATION: are the INPUT RULES enforced? Which inputs are accepted, which are refused?
   The rules: the amount must be a number from 0 to 1000000000, and both currencies must be
   in the table, written in capital letters. A refused input gives exit code 1. */
static void test_validation(void) {
    heading("VALIDATION", "Are the INPUT RULES enforced? (what is accepted, what is refused)");
    const char *type = "validation";
    char out[400], name[100];
    struct { const char *input; int code; } rules[] = {
        {"100 EUR USD",         0},    /* a normal input: accepted */
        {"0 EUR USD",           0},    /* zero is allowed: accepted */
        {"-5 EUR USD",          1},    /* a negative amount: refused */
        {"abc EUR USD",         1},    /* text instead of a number: refused */
        {"nan EUR USD",         1},    /* "not a number" is not a real amount: refused */
        {"2000000000 EUR USD",  1},    /* more than 1000000000: refused */
        {"100 EUR XYZ",         1},    /* a currency that is not in the table: refused */
        {"100 eur usd",         1},    /* small letters: refused (the website changes them to capitals first) */
        {"100 EUR",             1},    /* the second currency is missing: refused */
    };
    for (size_t i = 0; i < sizeof rules / sizeof rules[0]; i++) {
        if (rules[i].code == 0) {
            snprintf(name, sizeof name, "'%s' is accepted", rules[i].input);
        } else {
            snprintf(name, sizeof name, "'%s' is refused with exit code %d", rules[i].input, rules[i].code);
        }
        check_code(type, name, run_converter(rules[i].input, out, sizeof out), rules[i].code);
    }
}

/* ===============================================================
   NON-FUNCTIONAL: not WHAT it does, but HOW WELL it does it
   =============================================================== */

/* SECURITY: can it be abused? Text that looks like a command must only be refused.
   If it ran, it would create the file "converter_pwned". An extremely long currency code
   must be refused too, without crashing. We also check the container is not root. */
static void test_security(void) {
    heading("SECURITY", "Can it be ABUSED?");
    const char *type = "security";
    char out[400];
    remove("converter_pwned");
    int code1 = run_converter("100 EUR USD; touch converter_pwned", out, sizeof out);
    int code2 = run_converter("100 EUR $(touch converter_pwned)", out, sizeof out);
    check(type, "a command hidden in the input is refused, not run",
          code1 == 1 && code2 == 1 && !file_exists("converter_pwned"));

    char too_long[400] = "100 EUR ";
    size_t length = strlen(too_long);
    memset(too_long + length, 'A', 300);          /* 300 letters A: far more than the program expects */
    too_long[length + 300] = '\0';
    check_code(type, "a 300-letter currency code is refused, the program does not crash",
               run_converter(too_long, out, sizeof out), 1);

    if (website("/api/convert?amount=100&from=EUR&to=%24%28touch%20converter_pwned%29", 0, out, sizeof out) != 0) {
        skip(type, "a command hidden in the website request is refused", "needs curl and the website: python3 server.py");
    } else {
        check(type, "a command hidden in the website request is refused, not run",
              strstr(out, "error") != NULL && !file_exists("converter_pwned"));
    }
    check(type, "the Dockerfile does not run the program as root",
          run("grep -q 'USER appuser' Dockerfile", out, sizeof out) == 0);
}

/* PERFORMANCE: is it fast enough? The limit is generous so that slow computers pass too. */
static void test_performance(void) {
    heading("PERFORMANCE", "Is it FAST ENOUGH?");
    const char *type = "performance";
    char out[400], detail[100];
    double start = now();
    for (int i = 0; i < 20; i++) run_converter(EXAMPLE_INPUT, out, sizeof out);
    double seconds = now() - start;
    snprintf(detail, sizeof detail, "20 runs took %.2f seconds", seconds);
    report(type, "20 runs take less than 5 seconds", seconds < 5, detail);
}

/* ===============================================================
   Every C program starts at main(). We build the program, run every test, and report.
   =============================================================== */
int main(void) {
    char build_output[1000];

    /* Build the program we are going to test: converter.c -> converter_test */
    int build_code = run("gcc -Wall -Wextra -o converter_test converter.c", build_output, sizeof build_output);

    family("TIMING: when do I run the test?   smoke -> sanity -> regression");
    test_smoke(build_code, build_output);
    if (build_code != 0) {              /* without the program, the other tests cannot run */
        printf("\nThe program does not compile, so the other tests were not run:\n%s", build_output);
    } else {
        test_sanity();
        test_regression();

        family("SIZE: how much is tested at once?   unit -> integration -> system -> end to end");
        test_unit();
        test_integration();
        test_system();
        test_end_to_end();

        family("VIEWPOINT: what, or whose need, is checked?   acceptance, UI, API, validation");
        test_acceptance();
        test_ui();
        test_api();
        test_validation();

        family("NON-FUNCTIONAL: HOW WELL does it work?");
        test_security();
        test_performance();
    }

    remove("converter_test");              /* clean up the files we made */
    remove("converter_pwned");

    printf("\n%d passed, %d failed, %d skipped\n", passed, failed, skipped);
    if (failed == 0) {
        printf("All tests passed\n");
    } else {
        printf("Some tests failed\n");
    }

    /* The exit code: 0 = success, anything else = failure.
       GitHub Actions reads this number. If it is not 0, the pipeline turns red. */
    return failed ? 1 : 0;
}
