#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

/*
 * A tiny, dependency-free test helper for C: each test is a void function and
 * main() runs a table of them, reporting per-test pass/fail and returning a
 * non-zero exit code when anything fails.
 */

#include <stdio.h>

extern int test_checks;
extern int test_failures;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        test_checks++;                                                                             \
        if (!(cond)) {                                                                             \
            test_failures++;                                                                       \
            printf("  FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__);                             \
        }                                                                                          \
    } while (0)

#define CHECK_EQ(a, b) CHECK((a) == (b))

#endif /* TEST_FRAMEWORK_H */
