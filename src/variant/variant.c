#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "variant.h"
#include "common/gen.h"

static void print_picks(unsigned long long n)
{
    static const char *sched[] = {"hrm", "lottery", "mlfq"};
    static const char *sync[] = {"rw", "barber", "smokers"};
    static const char *alloc[] = {"next", "buddy"};
    static const char *page[] = {"clock", "lfu"};
    unsigned v = (unsigned)(n % 36);

    printf("v = %u\n", v);
    printf("scheduler: %s\n", sched[v % 3]);
    printf("sync: %s\n", sync[(v / 3) % 3]);
    printf("allocator: %s\n", alloc[(v / 9) % 2]);
    printf("page replacement: %s\n", page[(v / 18) % 2]);
}

static void print_workload(void)
{
    unsigned arrival = 0;

    for (int i = 1; i <= 8; i++) {
        /* The order of gen_next calls must not change. */
        arrival += gen_next(4);
        unsigned priority = gen_next(5);
        unsigned count = 1 + 2 * gen_next(3);

        printf("P%d %u %u", i, arrival, priority);
        for (unsigned b = 0; b < count; b++)
            printf(" %u", 1 + (unsigned)gen_next(8));
        printf("\n");
    }
}

static void print_refs(void)
{
    for (int i = 0; i < 30; i++)
        printf("%s%u", i ? " " : "", (unsigned)gen_next(8));
    printf("\n");
}

static int fail(const char *message)
{
    fprintf(stderr, "Error: %s\n", message);
    return 1;
}

int variant_command(int argc, char *argv[])
{
    if (argc < 2 || argc > 3)
        return fail("usage: minios variant STUDENT_NO [--workload | --refs]");

    const char *text = argv[1];
    if (*text == '\0' || strspn(text, "0123456789") != strlen(text))
        return fail("student number must contain only digits");

    errno = 0;
    unsigned long long n = strtoull(text, NULL, 10);
    if (errno != 0)
        return fail("student number is too large");

    gen_seed((uint32_t)n);

    if (argc == 2)
        print_picks(n);
    else if (strcmp(argv[2], "--workload") == 0)
        print_workload();
    else if (strcmp(argv[2], "--refs") == 0)
        print_refs();
    else
        return fail("unknown variant option");

    return 0;
}
