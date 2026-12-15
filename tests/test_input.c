
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/common/input.h"

#define TEMP_FILE "tests/.input_test_tmp.txt"

static int write_test_file(const char *content)
{
    FILE *file = fopen(TEMP_FILE, "w");

    if (file == NULL) {
        return 0;
    }

    fputs(content, file);
    fclose(file);

    return 1;
}

static int run_test(const char *name,
                    const char *content,
                    int expected_success,
                    int max_processes)
{
    Process processes[10];
    int count = 0;

    if (!write_test_file(content)) {
        printf("[FAIL] %s: Could not create test file\n", name);
        return 0;
    }

    int result = load_processes(
        TEMP_FILE, processes, &count, max_processes
    );

    remove(TEMP_FILE);

    if (result == expected_success &&
        (!expected_success || count > 0)) {
        printf("[PASS] %s\n", name);
        return 1;
    }

    printf("[FAIL] %s\n", name);
    return 0;
}

int main(void)
{
    int passed = 0;
    int total = 10;

    passed += run_test(
        "Valid workload",
        "1 0 2 3 2 1\n2 1 1 1\n",
        1, 10
    );

    passed += run_test(
        "Minimum valid workload",
        "1 0 0 1\n",
        1, 10
    );

    passed += run_test(
        "Negative burst",
        "1 0 2 -5\n",
        0, 10
    );

    passed += run_test(
        "Duplicate PID",
        "1 0 2 3\n1 1 1 2\n",
        0, 10
    );

    passed += run_test(
        "Empty workload",
        "",
        0, 10
    );

    passed += run_test(
        "Invalid numeric value",
        "1 abc 2 3\n",
        0, 10
    );

    passed += run_test(
        "Negative arrival time",
        "1 -1 2 3\n",
        0, 10
    );

    passed += run_test(
        "Maximum process count exceeded",
        "1 0 2 3\n2 1 1 2\n",
        0, 1
    );

    char workload[4096] = "1 0 2";

    for (int i = 0; i < 31; i++) {
        strcat(workload, " 1");
    }

    strcat(workload, "\n");

    passed += run_test(
        "Maximum valid burst count (31)",
        workload,
        1, 10
    );

    strcpy(workload, "2 0 2");

    for (int i = 0; i < 32; i++) {
        strcat(workload, " 1");
    }

    strcat(workload, "\n");

    passed += run_test(
        "Invalid even burst count (32)",
        workload,
        0, 10
    );

    printf("\nTest results: %d/%d passed\n", passed, total);

    return (passed == total) ? 0 : 1;
}
