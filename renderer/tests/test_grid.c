#include "grid.h"
#include "tui.h"
#include "meal_plan.h"
#include "date_utils.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

static int tests_run = 0;
static int tests_failed = 0;

#define TEST(name) do { printf("  %s ... ", name); tests_run++; } while(0)
#define PASS() printf("ok\n")
#define FAIL(msg) do { printf("FAIL (%s)\n", msg); tests_failed++; } while(0)
#define ASSERT(cond, msg) do { if (!(cond)) { FAIL(msg); return; } } while(0)
#define ASSERT_EQ(a, b, msg) do { if ((a) != (b)) { FAIL(msg); return; } } while(0)

static void test_days_in_month_normal(void) {
    TEST("days_in_month normal");
    ASSERT_EQ(days_in_month(2026, 1), 31, "Jan");
    ASSERT_EQ(days_in_month(2026, 2), 28, "Feb");
    ASSERT_EQ(days_in_month(2026, 4), 30, "Apr");
    PASS();
}

static void test_days_in_month_leap(void) {
    TEST("days_in_month leap year");
    ASSERT_EQ(days_in_month(2024, 2), 29, "2024 Feb");
    ASSERT_EQ(days_in_month(2000, 2), 29, "2000 Feb");
    ASSERT_EQ(days_in_month(2100, 2), 28, "2100 Feb (not leap)");
    PASS();
}

static void test_month_first_row_alignment(void) {
    TEST("month grid aligns day 1 under its weekday");
    const char *path = "/tmp/bobismft_test_grid.out";
    fflush(stdout);
    int saved = dup(STDOUT_FILENO);
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    ASSERT(saved >= 0 && fd >= 0, "redirect");
    dup2(fd, STDOUT_FILENO);
    close(fd);

    TermSize ts = {24, 80};
    grid_draw_month(2026, 12, NULL, 0, ts);
    fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);

    char text[4096];
    FILE *f = fopen(path, "r");
    ASSERT(f, "open capture");
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    fclose(f);
    unlink(path);
    text[n] = '\0';

    ASSERT(strstr(text, "\n          1   2") != NULL, "first row alignment");
    PASS();
}

static void test_view_count(void) {
    TEST("view count is 3");
    ASSERT_EQ(VIEW_COUNT, 3, "daily/weekly/monthly");
    PASS();
}

int main(void) {
    printf("grid tests:\n");
    test_days_in_month_normal();
    test_days_in_month_leap();
    test_month_first_row_alignment();
    test_view_count();

    printf("\n%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
