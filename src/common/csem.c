#include "csem.h"

void csem_init(csem_t *s, int value)
{
    pthread_mutex_init(&s->mutex, NULL);
    pthread_cond_init(&s->cond, NULL);
    s->value = value;
}

void csem_wait(csem_t *s)
{
    pthread_mutex_lock(&s->mutex);
    /* "while", not "if": a thread can wake up and find the value still 0. */
    while (s->value == 0)
        pthread_cond_wait(&s->cond, &s->mutex);
    s->value--;
    pthread_mutex_unlock(&s->mutex);
}

void csem_post(csem_t *s)
{
    pthread_mutex_lock(&s->mutex);
    s->value++;
    pthread_cond_signal(&s->cond);
    pthread_mutex_unlock(&s->mutex);
}

void csem_destroy(csem_t *s)
{
    pthread_mutex_destroy(&s->mutex);
    pthread_cond_destroy(&s->cond);
}
