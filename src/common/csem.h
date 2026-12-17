#ifndef CSEM_H
#define CSEM_H

#include <pthread.h>

/* Counting semaphore built only from a mutex and a condition variable. */
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int value;
} csem_t;

void csem_init(csem_t *s, int value);
void csem_wait(csem_t *s);
void csem_post(csem_t *s);
void csem_destroy(csem_t *s);

#endif
