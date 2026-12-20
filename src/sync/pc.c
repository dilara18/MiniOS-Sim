#include <stdio.h>
#include <stdlib.h>

#include "sync.h"
#include "common/csem.h"

static int *buffer, *seen;
static int cap, total, head, tail, count;
static int next_item = 1, taken;
static csem_t empty_slots, full_slots;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; /* protects all above */
static double start_time;

typedef struct {
    int id;
    unsigned rng;
} Worker;

static void *producer(void *arg)
{
    Worker *w = arg;

    for (;;) {
        pthread_mutex_lock(&lock);
        int item = next_item <= total ? next_item++ : 0;
        pthread_mutex_unlock(&lock);
        if (item == 0)
            return NULL;

        sync_sleep_us(sync_rand(&w->rng, 500));
        csem_wait(&empty_slots); /* wait outside the mutex */
        pthread_mutex_lock(&lock);
        buffer[tail] = item;
        tail = (tail + 1) % cap;
        count++;
        sync_check(count >= 0 && count <= cap, "buffer count in range");
        printf("[%.4f] P%d put item %d (count=%d/%d)\n",
               sync_now() - start_time, w->id, item, count, cap);
        pthread_mutex_unlock(&lock);
        csem_post(&full_slots);
    }
}

static void *consumer(void *arg)
{
    Worker *w = arg;

    for (;;) {
        /* Reserve one item first, so no consumer waits for an item
           that will never be produced. */
        pthread_mutex_lock(&lock);
        int more = taken < total;
        if (more)
            taken++;
        pthread_mutex_unlock(&lock);
        if (!more)
            return NULL;

        csem_wait(&full_slots);
        pthread_mutex_lock(&lock);
        int item = buffer[head];
        head = (head + 1) % cap;
        count--;
        sync_check(count >= 0 && count <= cap, "buffer count in range");
        sync_check(item >= 1 && item <= total, "item in range");
        sync_check(seen[item] == 0, "no duplicate item");
        seen[item]++;
        printf("[%.4f] C%d got item %d (count=%d/%d)\n",
               sync_now() - start_time, w->id, item, count, cap);
        pthread_mutex_unlock(&lock);
        csem_post(&empty_slots);
        sync_sleep_us(sync_rand(&w->rng, 500));
    }
}

int pc_run(int producers, int consumers, int capacity, int items, unsigned seed)
{
    pthread_t t[63];
    Worker w[63];

    cap = capacity;
    total = items;
    buffer = calloc((size_t)cap, sizeof *buffer);
    seen = calloc((size_t)total + 1, sizeof *seen);
    sync_check(buffer && seen, "memory allocation");
    csem_init(&empty_slots, cap);
    csem_init(&full_slots, 0);
    start_time = sync_now();

    for (int i = 0; i < producers + consumers; i++) {
        int is_producer = i < producers;

        w[i].id = is_producer ? i + 1 : i - producers + 1;
        w[i].rng = seed + (unsigned)i * 7919u;
        sync_start(&t[i], is_producer ? producer : consumer, &w[i]);
    }
    for (int i = 0; i < producers + consumers; i++)
        pthread_join(t[i], NULL);

    long consumed = 0, sum = 0;
    for (int i = 1; i <= total; i++) {
        sync_check(seen[i] == 1, "every item consumed exactly once");
        consumed += seen[i];
        sum += (long)i * seen[i];
    }
    sync_check(sum == (long)total * (total + 1) / 2, "checksum");
    printf("consumed: %ld/%d checksum: %ld\nVERIFIED\n", consumed, total, sum);

    csem_destroy(&empty_slots);
    csem_destroy(&full_slots);
    free(buffer);
    free(seen);
    return 0;
}
