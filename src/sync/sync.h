#ifndef SYNC_H
#define SYNC_H

#include <pthread.h>

/* argv[0] is "sync". Returns the exit status. */
int sync_command(int argc, char *argv[]);

int race_run(int threads, long increments, int unsafe);
int pc_run(int producers, int consumers, int capacity, int items, unsigned seed);
int philo_run(int n, int meals, const char *strategy, unsigned seed);
int smokers_run(int rounds, unsigned seed);

/* Helpers shared by the four problems. */
double sync_now(void);                      /* seconds, monotonic clock */
void sync_sleep_us(unsigned us);
unsigned sync_rand(unsigned *state, unsigned k); /* 0..k-1, one state per thread */
void sync_start(pthread_t *t, void *(*fn)(void *), void *arg);
void sync_check(int ok, const char *what);  /* invariant assertion */

#endif
