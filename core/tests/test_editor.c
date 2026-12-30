#include "editor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

static int tests_run = 0;
static int tests_failed = 0;

#define TEST(name) do { printf("  %s ... ", name); tests_run++; } while(0)
#define PASS() printf("ok\n")
#define FAIL(msg) do { printf("FAIL (%s)\n", msg); tests_failed++; } while(0)
#define ASSERT(cond, msg) do { if (!(cond)) { FAIL(msg); return; } } while(0)
#define ASSERT_EQ(a, b, msg) do { if ((a) != (b)) { FAIL(msg); return; } } while(0)
#define ASSERT_STR_EQ(a, b, msg) do { if (strcmp(a, b) != 0) { FAIL(msg); return; } } while(0)

static void test_edit_with_true(void) {
    TEST("edit with true (no-op)");
    char *out = NULL;
    size_t len = 0;
    setenv("EDITOR", "/usr/bin/true", 1);
    int ok = open_editor("hello world", 11, &out, &len);
    ASSERT(ok, "should succeed");
    ASSERT_STR_EQ(out, "hello world", "content preserved");
    free(out);
    PASS();
}

static void test_edit_empty_content(void) {
    TEST("edit with empty initial content");
    char *out = NULL;
    size_t len = 0;
    setenv("EDITOR", "/usr/bin/true", 1);
    int ok = open_editor("", 0, &out, &len);
    ASSERT(ok, "should succeed");
    ASSERT_STR_EQ(out, "", "empty result");
    free(out);
    PASS();
}

static void test_edit_modify_content(void) {
    TEST("edit that modifies content");
    char *out = NULL;
    size_t len = 0;

    char script[] = "/tmp/bobismft_test_editor.sh";
    FILE *sf = fopen(script, "w");
    ASSERT(sf, "create script");
    fprintf(sf, "#!/bin/sh\necho 'modified content' > \"$1\"\n");
    fclose(sf);
    chmod(script, 0755);

    setenv("EDITOR", script, 1);
    int ok = open_editor("original", 8, &out, &len);
    ASSERT(ok, "should succeed");
    ASSERT_STR_EQ(out, "modified content\n", "content modified");
    free(out);
    unlink(script);
    PASS();
}

static void test_edit_bad_editor(void) {
    TEST("edit with failing editor");
    char *out = NULL;
    size_t len = 0;
    setenv("EDITOR", "/usr/bin/false", 1);
    int ok = open_editor("content", 7, &out, &len);
    ASSERT(!ok, "should fail");
    PASS();
}

static void test_edit_editor_with_args(void) {
    TEST("EDITOR with an argument");
    char *out = NULL;
    size_t len = 0;
    const char *script = "/tmp/bobismft_test_editor3.sh";
    FILE *sf = fopen(script, "w");
    ASSERT(sf, "create script");
    fprintf(sf, "#!/bin/sh\necho fixed > \"$1\"\n");
    fclose(sf);

    setenv("EDITOR", "/bin/sh /tmp/bobismft_test_editor3.sh", 1);
    int ok = open_editor("original", 8, &out, &len);
    unlink(script);
    ASSERT(ok, "should succeed");
    ASSERT_STR_EQ(out, "fixed\n", "content");
    free(out);
    PASS();
}

static void test_edit_visual_precedence(void) {
    TEST("VISUAL takes precedence over EDITOR");
    char *out = NULL;
    size_t len = 0;
    setenv("EDITOR", "/usr/bin/false", 1);
    setenv("VISUAL", "/usr/bin/true", 1);
    int ok = open_editor("kept", 4, &out, &len);
    unsetenv("VISUAL");
    ASSERT(ok, "VISUAL should be used");
    ASSERT_STR_EQ(out, "kept", "content");
    free(out);
    PASS();
}

int main(void) {
    unsetenv("VISUAL");
    printf("editor tests:\n");
    test_edit_with_true();
    test_edit_empty_content();
    test_edit_modify_content();
    test_edit_bad_editor();
    test_edit_editor_with_args();
    test_edit_visual_precedence();

    printf("\n%d tests, %d failed\n", tests_run, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}