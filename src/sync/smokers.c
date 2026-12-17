#include <stdio.h>

#include "sync.h"
#include "common/csem.h"

/* Ingredients: 0 tobacco, 1 paper, 2 matches. Smoker i owns ingredient i. */
static const char *names[] = {"tobacco", "paper", "matches"};

static csem_t table_empty;
static csem_t ingredient[3]; /* posted by the agent, awaited by pusher i */
static csem_t smoker[3];     /* posted by a pusher */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER; /* protects state below */
static int on_table[3];
static int expected;         /* smoker who must smoke in this round */
static int smoked, done;
static int total_rounds;
static unsigned agent_rng;

static void *agent(void *arg)
{
    (void)arg;
    for (int r = 1; r <= total_rounds; r++) {
        csem_wait(&table_empty);
        int missing = (int)sync_rand(&agent_rng, 3);
        int a = (missing + 1) % 3, b = (missing + 2) % 3;

        sync_sleep_us(sync_rand(&agent_rng, 500));
        pthread_mutex_lock(&lock);
        expected = missing;
        printf("round %d: agent puts %s and %s\n", r, names[a], names[b]);
        pthread_mutex_unlock(&lock);
        csem_post(&ingredient[a]);
        csem_post(&ingredient[b]);
    }

    csem_wait(&table_empty); /* the last smoker has finished */
    pthread_mutex_lock(&lock);
    done = 1;
    pthread_mutex_unlock(&lock);
    for (int i = 0; i < 3; i++) {
        csem_post(&ingredient[i]);
        csem_post(&smoker[i]);
    }
    return NULL;
}

/* A pusher never holds an ingredient while waiting for another one.
   The second pusher to arrive sees both and wakes the right smoker. */
static void *pusher(void *arg)
{
    int i = *(int *)arg;

    for (;;) {
        csem_wait(&ingredient[i]);
        pthread_mutex_lock(&lock);
        if (done) {
            pthread_mutex_unlock(&lock);
            return NULL;
        }
        on_table[i] = 1;
        for (int j = 0; j < 3; j++) {
            if (j != i && on_table[j]) {
                on_table[i] = on_table[j] = 0;
                csem_post(&smoker[3 - i - j]);
                break;
            }
        }
        pthread_mutex_unlock(&lock);
    }
}

static void *smoke(void *arg)
{
    int i = *(int *)arg;

    for (;;) {
        csem_wait(&smoker[i]);
        pthread_mutex_lock(&lock);
        if (done) {
            pthread_mutex_unlock(&lock);
            return NULL;
        }
        sync_check(i == expected, "the correct smoker smokes");
        smoked++;
        printf("smoker with %s smokes\n", names[i]);
        pthread_mutex_unlock(&lock);
        csem_post(&table_empty);
    }
}

int smokers_run(int rounds, unsigned seed)
{
    pthread_t a, p[3], s[3];
    int id[3] = {0, 1, 2};

    total_rounds = rounds;
    agent_rng = seed;
    csem_init(&table_empty, 1);
    for (int i = 0; i < 3; i++) {
        csem_init(&ingredient[i], 0);
        csem_init(&smoker[i], 0);
    }
    for (int i = 0; i < 3; i++) {
        sync_start(&p[i], pusher, &id[i]);
        sync_start(&s[i], smoke, &id[i]);
    }
    sync_start(&a, agent, NULL);

    pthread_join(a, NULL);
    for (int i = 0; i < 3; i++) {
        pthread_join(p[i], NULL);
        pthread_join(s[i], NULL);
    }

    sync_check(smoked == rounds, "exactly ROUNDS cigarettes");
    printf("cigarettes: %d\nVERIFIED\n", smoked);

    csem_destroy(&table_empty);
    for (int i = 0; i < 3; i++) {
        csem_destroy(&ingredient[i]);
        csem_destroy(&smoker[i]);
    }
    return 0;
}
