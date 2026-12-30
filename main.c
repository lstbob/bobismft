#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "storage.h"
#include "commands.h"

#define VERSION "0.2.0"

static void print_usage(void) {
    printf("ohbobismft -- diet planner v%s\n", VERSION);
    printf("Usage:\n");
    printf("  ohbobismft              Show meal plan grid (default)\n");
    printf("  ohbobismft nmp          New meal plan (default: tomorrow)\n");
    printf("  ohbobismft nmp -w       New weekly meal plan\n");
    printf("  ohbobismft nmp -d DATE  New meal plan for DATE\n");
    printf("  ohbobismft smp          Show meal plan grid\n");
    printf("  ohbobismft smp -d DATE  Show grid starting at DATE\n");
    printf("  ohbobismft -h, --help   Show this help\n");
    printf("  ohbobismft -v, --version Show version\n");
    printf("\nData directory: %s\n", storage_dir());
}

int main(int argc, char *argv[]) {
    if (!storage_init()) {
        fprintf(stderr, "error: could not initialize data storage\n");
        return 1;
    }

    if (argc < 2) {
        return cmd_smp(argc, argv);
    }

    if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        print_usage();
        return 0;
    }

    if (strcmp(argv[1], "-v") == 0 || strcmp(argv[1], "--version") == 0) {
        printf("ohbobismft (meal) v%s\n", VERSION);
        return 0;
    }

    if (strcmp(argv[1], "nmp") == 0) {
        return cmd_nmp(argc, argv);
    }

    if (strcmp(argv[1], "smp") == 0) {
        return cmd_smp(argc, argv);
    }

    print_usage();
    return 1;
}
