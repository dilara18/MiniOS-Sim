#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sync.h"

double sync_now(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

void sync_sleep_us(unsigned us)
{
    struct timespec ts = {us / 1000000, (long)(us % 1000000) * 1000};

    nanosleep(&ts, NULL);
}

unsigned sync_rand(unsigned *state, unsigned k)
{
    *state = (*state * 1103515245u + 12345u) & 0x7fffffffu;
    return (*state >> 16) % k;
}

void sync_start(pthread_t *t, void *(*fn)(void *), void *arg)
{
    if (pthread_create(t, NULL, fn, arg) != 0) {
        fprintf(stderr, "Error: could not create thread\n");
        exit(1);
    }
}

/* Unlike assert(), this cannot be switched off with NDEBUG. */
void sync_check(int ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "Error: invariant violated: %s\n", what);
        exit(1);
    }
}

static int fail(const char *message)
{
    fprintf(stderr, "Error: %s\n", message);
    return 1;
}

static int parse_number(const char *text, long min, long max, long *out)
{
    char *end;

    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value < min || value > max)
        return 0;
    *out = value;
    return 1;
}

/* One "-x VALUE" option of a subcommand. */
typedef struct {
    const char *name;
    long min, max, value;
    int seen;
} Option;

static int parse_options(int argc, char *argv[], Option *opts, int count,
                         const char **strategy, int *unsafe)
{
    for (int i = 2; i < argc; i++) {
        if (unsafe && strcmp(argv[i], "--unsafe") == 0) {
            *unsafe = 1;
            continue;
        }
        if (i + 1 >= argc)
            return 0;
        if (strategy && strcmp(argv[i], "--strategy") == 0) {
            *strategy = argv[++i];
            continue;
        }

        int k = 0;
        while (k < count && strcmp(argv[i], opts[k].name) != 0)
            k++;
        if (k == count || !parse_number(argv[++i], opts[k].min, opts[k].max,
                                        &opts[k].value))
            return 0;
        opts[k].seen = 1;
    }

    /* Every option except --seed is required. */
    for (int k = 0; k < count; k++)
        if (!opts[k].seen && strcmp(opts[k].name, "--seed") != 0)
            return 0;
    return 1;
}

int sync_command(int argc, char *argv[])
{
    if (argc < 2)
        return fail("usage: minios sync race|pc|philo|smokers ...");

    const char *what = argv[1];

    if (strcmp(what, "rw") == 0 || strcmp(what, "barber") == 0)
        return fail("not implemented");

    if (strcmp(what, "race") == 0) {
        Option o[] = {{"-t", 1, 63, 0, 0}, {"-n", 1, 10000000, 0, 0}};
        int unsafe = 0;

        if (!parse_options(argc, argv, o, 2, NULL, &unsafe))
            return fail("usage: minios sync race -t THREADS -n INCREMENTS [--unsafe]");
        return race_run((int)o[0].value, o[1].value, unsafe);
    }

    if (strcmp(what, "pc") == 0) {
        Option o[] = {{"-p", 1, 62, 0, 0}, {"-c", 1, 62, 0, 0},
                      {"-b", 1, 10000, 0, 0}, {"-n", 1, 10000, 0, 0},
                      {"--seed", 0, 2147483647, 1, 0}};

        if (!parse_options(argc, argv, o, 5, NULL, NULL) ||
            o[0].value + o[1].value > 63)
            return fail("usage: minios sync pc -p P -c C -b BUFFER -n ITEMS [--seed S]");
        return pc_run((int)o[0].value, (int)o[1].value, (int)o[2].value,
                      (int)o[3].value, (unsigned)o[4].value);
    }

    if (strcmp(what, "philo") == 0) {
        Option o[] = {{"-n", 2, 62, 0, 0}, {"-m", 1, 1000, 0, 0},
                      {"--seed", 0, 2147483647, 1, 0}};
        const char *strategy = NULL;

        if (!parse_options(argc, argv, o, 3, &strategy, NULL) || !strategy ||
            (strcmp(strategy, "naive") && strcmp(strategy, "ordered") &&
             strcmp(strategy, "waiter")))
            return fail("usage: minios sync philo -n N -m MEALS "
                        "--strategy naive|ordered|waiter [--seed S]");
        return philo_run((int)o[0].value, (int)o[1].value, strategy,
                         (unsigned)o[2].value);
    }

    if (strcmp(what, "smokers") == 0) {
        Option o[] = {{"-n", 1, 5000, 0, 0}, {"--seed", 0, 2147483647, 1, 0}};

        if (!parse_options(argc, argv, o, 2, NULL, NULL))
            return fail("usage: minios sync smokers -n ROUNDS [--seed S]");
        return smokers_run((int)o[0].value, (unsigned)o[1].value);
    }

    return fail("unknown sync problem");
}
