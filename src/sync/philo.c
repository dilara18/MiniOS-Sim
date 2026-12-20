#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sync.h"
#include "common/csem.h"

#define MAXP 62

/* Each fork is a binary semaphore. */
static csem_t forks[MAXP], table;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; /* protects state below */
static int holder[MAXP];   /* fork -> philosopher, -1 if free */
static int waiting[MAXP];  /* philosopher -> fork wanted, -1 if none */
static int eaten[MAXP];
static double longest[MAXP];
static long progress;
static int left_ready;
static pthread_cond_t all_left = PTHREAD_COND_INITIALIZER;
static int finished;
static int count_p, meals_each, naive, waiter;

typedef struct {
    int id;
    unsigned rng;
} Philo;

static void take(int p, int f)
{
    pthread_mutex_lock(&lock);
    waiting[p] = f;
    pthread_mutex_unlock(&lock);

    csem_wait(&forks[f]);

    pthread_mutex_lock(&lock);
    waiting[p] = -1;
    holder[f] = p;
    progress++;
    pthread_mutex_unlock(&lock);
}

static void put_down(int f)
{
    pthread_mutex_lock(&lock);
    holder[f] = -1;
    pthread_mutex_unlock(&lock);
    csem_post(&forks[f]);
}

static void *philosopher(void *arg)
{
    Philo *ph = arg;
    int p = ph->id;
    int first = p, second = (p + 1) % count_p; /* left, right */

    /* ordered: always take the lower numbered fork first */
    if (!naive && !waiter && first > second) {
        first = second;
        second = p;
    }

    for (int m = 0; m < meals_each; m++) {
        sync_sleep_us(sync_rand(&ph->rng, 500)); /* think */
        double asked = sync_now();

        if (waiter)
            csem_wait(&table);
        take(p, first);
        /* For the demonstration, every philosopher holds its left fork
           before anyone tries the right fork on the first meal. */
        if (naive && m == 0) {
            pthread_mutex_lock(&lock);
            left_ready++;
            if (left_ready == count_p)
                pthread_cond_broadcast(&all_left);
            while (left_ready < count_p)
                pthread_cond_wait(&all_left, &lock);
            pthread_mutex_unlock(&lock);
        }
        take(p, second);

        double waited = sync_now() - asked;
        sync_sleep_us(sync_rand(&ph->rng, 500)); /* eat */

        pthread_mutex_lock(&lock);
        eaten[p]++;
        if (waited > longest[p])
            longest[p] = waited;
        pthread_mutex_unlock(&lock);

        put_down(second);
        put_down(first);
        if (waiter)
            csem_post(&table);
    }
    return NULL;
}

/* Called with the lock held. */
static void report_deadlock(void)
{
    printf("DEADLOCK suspected\n");
    for (int p = 0; p < count_p; p++) {
        printf("P%d holds", p);
        for (int f = 0; f < count_p; f++)
            if (holder[f] == p)
                printf(" fork %d", f);
        if (waiting[p] >= 0)
            printf(", waits for fork %d", waiting[p]);
        printf("\n");
    }
    fflush(stdout);
}

static void *watchdog(void *arg)
{
    long last = -1;
    double since = sync_now();

    (void)arg;
    for (;;) {
        sync_sleep_us(100000);
        pthread_mutex_lock(&lock);
        if (finished) {
            pthread_mutex_unlock(&lock);
            return NULL;
        }
        if (progress != last) {
            last = progress;
            since = sync_now();
        } else if (sync_now() - since >= 2.0) {
            report_deadlock();
            exit(2); /* the blocked threads can never be joined */
        }
        pthread_mutex_unlock(&lock);
    }
}

int philo_run(int n, int meals, const char *strategy, unsigned seed)
{
    pthread_t t[MAXP], dog;
    Philo ph[MAXP];

    count_p = n;
    meals_each = meals;
    naive = strcmp(strategy, "naive") == 0;
    waiter = strcmp(strategy, "waiter") == 0;
    csem_init(&table, n - 1);
    for (int i = 0; i < n; i++) {
        csem_init(&forks[i], 1);
        holder[i] = waiting[i] = -1;
    }

    sync_start(&dog, watchdog, NULL);
    for (int i = 0; i < n; i++) {
        ph[i].id = i;
        ph[i].rng = seed + (unsigned)i * 7919u;
        sync_start(&t[i], philosopher, &ph[i]);
    }
    for (int i = 0; i < n; i++)
        pthread_join(t[i], NULL);

    pthread_mutex_lock(&lock);
    finished = 1;
    pthread_mutex_unlock(&lock);
    pthread_join(dog, NULL);

    printf("strategy: %s\n", strategy);
    for (int i = 0; i < n; i++) {
        printf("P%d meals=%d longest_wait=%.4f s\n", i, eaten[i], longest[i]);
        csem_destroy(&forks[i]);
    }
    csem_destroy(&table);
    return 0;
}
