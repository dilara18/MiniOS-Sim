#include <stdio.h>

#include "sync.h"

static volatile long counter;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static long per_thread;
static int no_lock;

static void *worker(void *arg)
{
    (void)arg;
    for (long i = 0; i < per_thread; i++) {
        if (!no_lock)
            pthread_mutex_lock(&lock);
        counter++; /* load, add, store: not atomic */
        if (!no_lock)
            pthread_mutex_unlock(&lock);
    }
    return NULL;
}

int race_run(int threads, long increments, int unsafe)
{
    pthread_t t[63];

    counter = 0;
    per_thread = increments;
    no_lock = unsafe;

    double start = sync_now();
    for (int i = 0; i < threads; i++)
        sync_start(&t[i], worker, NULL);
    for (int i = 0; i < threads; i++)
        pthread_join(t[i], NULL);

    printf("mode: %s\n", unsafe ? "unsafe" : "mutex");
    printf("expected: %ld\n", (long)threads * increments);
    printf("actual: %ld\n", counter);
    printf("elapsed: %.4f s\n", sync_now() - start);
    return 0;
}
