#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "run.h"

#define PROCS 100
#define RESOURCES 16
#define STEPS 256
#define TICK_LIMIT 10000000

typedef enum { NEW, READY, RUNNING, BLOCKED, TERMINATED } State;
typedef enum { CPU, REQ, REL } Kind;
typedef struct { Kind kind; int values[RESOURCES]; } Step;
typedef struct {
    int pid, arrival, size, max[RESOURCES], alloc[RESOURCES];
    Step steps[STEPS];
    int nsteps, at, remaining, admitted, complete, blocked, block_start;
    int address, order;
    State state;
} Job;

typedef struct {
    int mem, total[RESOURCES], available[RESOURCES], nr, quantum;
    Job jobs[PROCS];
    int count;
} Kernel;

static int fail(const char *s)
{
    fprintf(stderr, "Error: %s\n", s);
    return 1;
}

static int number(const char *s, int *out)
{
    char *end;
    if (!s) return 0;
    errno = 0;
    long n = strtol(s, &end, 10);
    if (errno || end == s || *end || n < 0 || n > INT_MAX) return 0;
    *out = (int)n;
    return 1;
}

static int by_pid(const void *a, const void *b)
{
    const Job *x = a, *y = b;
    return (x->pid > y->pid) - (x->pid < y->pid);
}

static int parse(Kernel *k, FILE *fp)
{
    char line[16384];
    while (fgets(line, sizeof line, fp)) {
        if (strlen(line) == sizeof(line) - 1 &&
            line[sizeof(line)-2] != '\n' && fgetc(fp) != EOF)
            return 0;
        char *comment = strchr(line, '#');
        if (comment) *comment = 0;
        char *t = strtok(line, " \t\r\n");
        if (!t) continue;
        if (!strcmp(t, "MEM")) {
            if (k->mem || !number(strtok(NULL, " \t\r\n"), &k->mem) ||
                !k->mem || strtok(NULL, " \t\r\n")) return 0;
        } else if (!strcmp(t, "RES")) {
            if (k->nr) return 0;
            while ((t = strtok(NULL, " \t\r\n"))) {
                if (k->nr == RESOURCES || !number(t, &k->total[k->nr])) return 0;
                k->available[k->nr] = k->total[k->nr];
                k->nr++;
            }
            if (!k->nr) return 0;
        } else if (!strcmp(t, "QUANTUM")) {
            if (k->quantum || !number(strtok(NULL, " \t\r\n"), &k->quantum) ||
                !k->quantum || strtok(NULL, " \t\r\n")) return 0;
        } else {
            if (!k->mem || !k->nr || !k->quantum || k->count == PROCS) return 0;
            Job *p = &k->jobs[k->count];
            if (!number(t + (t[0] == 'P'), &p->pid) || !p->pid ||
                !number(strtok(NULL, " \t\r\n"), &p->arrival) ||
                !number(strtok(NULL, " \t\r\n"), &p->size) ||
                !p->size || p->size > k->mem) return 0;
            for (int i = 0; i < k->count; i++)
                if (k->jobs[i].pid == p->pid) return 0;
            for (int r = 0; r < k->nr; r++)
                if (!number(strtok(NULL, " \t\r\n"), &p->max[r]) ||
                    p->max[r] > k->total[r]) return 0;
            while ((t = strtok(NULL, " \t\r\n"))) {
                if (p->nsteps == STEPS) return 0;
                Step *s = &p->steps[p->nsteps];
                if (!strcmp(t, "CPU")) {
                    s->kind = CPU;
                    if (!number(strtok(NULL, " \t\r\n"), &s->values[0]) ||
                        !s->values[0]) return 0;
                } else {
                    if (!p->nsteps || p->steps[p->nsteps-1].kind != CPU) return 0;
                    if (!strcmp(t, "REQ")) s->kind = REQ;
                    else if (!strcmp(t, "REL")) s->kind = REL;
                    else return 0;
                    for (int r = 0; r < k->nr; r++)
                        if (!number(strtok(NULL, " \t\r\n"), &s->values[r])) return 0;
                }
                if (p->nsteps && s->kind == CPU && p->steps[p->nsteps-1].kind == CPU)
                    return 0;
                p->nsteps++;
            }
            if (!p->nsteps || p->steps[p->nsteps-1].kind != CPU) return 0;
            p->state = NEW;
            p->address = -1;
            p->admitted = -1;
            p->complete = -1;
            p->order = -1;
            p->remaining = p->steps[0].values[0];
            k->count++;
        }
    }
    if (ferror(fp) || !k->count) return 0;
    qsort(k->jobs, (size_t)k->count, sizeof(Job), by_pid);
    return 1;
}

/* Find the lowest-address gap among currently admitted jobs. */
static int first_fit(const Kernel *k, int size)
{
    int start = 0;
    for (;;) {
        int nearest = k->mem, end = start;
        for (int i = 0; i < k->count; i++) {
            const Job *p = &k->jobs[i];
            if (p->address >= start && p->address < nearest) {
                nearest = p->address;
                end = p->address + p->size;
            }
        }
        if (nearest - start >= size) return start;
        if (nearest == k->mem) return -1;
        start = end;
    }
}

static int safe(const Kernel *k)
{
    int work[RESOURCES], finished[PROCS] = {0};
    memcpy(work, k->available, sizeof work);
    for (int i = 0; i < k->count; i++)
        finished[i] = k->jobs[i].address < 0;
    for (;;) {
        int chosen = -1;
        for (int i = 0; i < k->count; i++) {
            if (finished[i]) continue;
            int r;
            for (r = 0; r < k->nr; r++)
                if (k->jobs[i].max[r] - k->jobs[i].alloc[r] > work[r]) break;
            if (r == k->nr) { chosen = i; break; }
        }
        if (chosen < 0) break;
        finished[chosen] = 1;
        for (int r = 0; r < k->nr; r++) work[r] += k->jobs[chosen].alloc[r];
    }
    for (int i = 0; i < k->count; i++) if (!finished[i]) return 0;
    return 1;
}

/* 0 granted, 1 unavailable, 2 unsafe, 3 invalid request. */
static int request(Kernel *k, Job *p, Step *s)
{
    for (int r = 0; r < k->nr; r++)
        if (s->values[r] > p->max[r] - p->alloc[r]) return 3;
    for (int r = 0; r < k->nr; r++)
        if (s->values[r] > k->available[r]) return 1;
    for (int r = 0; r < k->nr; r++) {
        k->available[r] -= s->values[r];
        p->alloc[r] += s->values[r];
    }
    if (safe(k)) return 0;
    for (int r = 0; r < k->nr; r++) {
        k->available[r] += s->values[r];
        p->alloc[r] -= s->values[r];
    }
    return 2;
}

static void print_step(const Kernel *k, const Job *p, int t, const Step *s,
                       const char *outcome)
{
    printf("t=%d P%d %s", t, p->pid, s->kind == REQ ? "REQ" : "REL");
    for (int r = 0; r < k->nr; r++) printf(" %d", s->values[r]);
    if (outcome) printf(" %s", outcome);
    putchar('\n');
}

static void terminate(Kernel *k, Job *p, int t, int invalid)
{
    for (int r = 0; r < k->nr; r++) {
        k->available[r] += p->alloc[r];
        p->alloc[r] = 0;
    }
    p->address = -1;
    p->state = TERMINATED;
    p->complete = t;
    printf("t=%d P%d %s\n", t, p->pid, invalid ? "ERROR" : "TERMINATED");
}

static int front(const Kernel *k, State state)
{
    int selected = -1;
    for (int i = 0; i < k->count; i++)
        if (k->jobs[i].state == state && k->jobs[i].order >= 0 &&
            (selected < 0 || k->jobs[i].order < k->jobs[selected].order))
            selected = i;
    return selected;
}

static void next_cpu(Job *p)
{
    p->at++;
    p->remaining = p->steps[p->at].values[0];
}

typedef struct { int pid, start, end; } Segment;
#define SEGMENTS 200000
static Segment gantt[SEGMENTS];

/* At completion, all jobs must have released their memory and resources.
   First fit must find the entire memory as one contiguous free range. */
static int report_final_state(const Kernel *k)
{
    for (int i = 0; i < k->count; i++) {
        const Job *p = &k->jobs[i];
        if (p->state != TERMINATED || p->address != -1)
            return fail("final memory still allocated");
        for (int r = 0; r < k->nr; r++)
            if (p->alloc[r] != 0)
                return fail("final process resources still allocated");
    }
    if (first_fit(k, k->mem) != 0)
        return fail("final memory is not one free block");

    for (int r = 0; r < k->nr; r++)
        if (k->available[r] != k->total[r])
            return fail("final resources not fully returned");

    printf("Final memory map: [0-%d FREE]\n", k->mem - 1);
    puts("Free blocks: 1");
    printf("Used memory: 0\nFree memory: %d\n", k->mem);
    printf("Available resources:");
    for (int r = 0; r < k->nr; r++)
        printf(" %d", k->available[r]);
    putchar('\n');
    return 0;
}

static int simulate_kernel(Kernel *k, int show_final_state)
{
    int count = 0, order = 0, current = -1, used = 0, segments = 0;
    int t = 0;
    while (count < k->count && t < TICK_LIMIT) {
        int expired = -1, released = 0;
        if (current >= 0) {
            Job *p = &k->jobs[current];
            if (!p->remaining) {
                p->at++;
                if (p->at == p->nsteps) {
                    terminate(k, p, t, 0);
                    count++; released = 1; current = -1;
                } else {
                    Step *s = &p->steps[p->at];
                    if (s->kind == REL) {
                        int invalid = 0;
                        for (int r = 0; r < k->nr; r++)
                            if (s->values[r] > p->alloc[r]) invalid = 1;
                        if (invalid) {
                            terminate(k, p, t, 1);
                            count++; released = 1; current = -1;
                        } else {
                            for (int r = 0; r < k->nr; r++) {
                                p->alloc[r] -= s->values[r];
                                k->available[r] += s->values[r];
                                if (s->values[r]) released = 1;
                            }
                            print_step(k, p, t, s, NULL);
                            next_cpu(p);
                        }
                    } else {
                        int decision = request(k, p, s);
                        if (!decision) {
                            print_step(k, p, t, s, "GRANTED");
                            next_cpu(p);
                        } else if (decision == 3) {
                            print_step(k, p, t, s, "ERROR");
                            terminate(k, p, t, 1);
                            count++; released = 1; current = -1;
                        } else {
                            print_step(k, p, t, s, decision == 1 ?
                                       "BLOCKED (not available)" : "BLOCKED (unsafe)");
                            p->state = BLOCKED;
                            p->order = order++;
                            p->block_start = t;
                            current = -1;
                        }
                    }
                }
            }
            if (current >= 0 && used >= k->quantum) {
                expired = current;
                current = -1;
            }
        }

        if (released) {
            int previous = -1;
            for (;;) {
                int i = -1;
                for (int j = 0; j < k->count; j++) {
                    Job *p = &k->jobs[j];
                    if (p->state == BLOCKED && p->order > previous &&
                        (i < 0 || p->order < k->jobs[i].order)) i = j;
                }
                if (i < 0) break;
                Job *p = &k->jobs[i];
                previous = p->order;
                Step *s = &p->steps[p->at];
                if (!request(k, p, s)) {
                    print_step(k, p, t, s, "GRANTED");
                    p->blocked += t - p->block_start;
                    next_cpu(p);
                    p->state = READY;
                    p->order = order++;
                }
            }
        }

        for (int i = 0; i < k->count; i++)
            if (k->jobs[i].state == NEW && k->jobs[i].order < 0 &&
                k->jobs[i].arrival <= t) k->jobs[i].order = order++;
        for (;;) {
            int i = front(k, NEW);
            if (i < 0) break;
            Job *p = &k->jobs[i];
            int address = first_fit(k, p->size);
            if (address < 0) break;
            p->address = address;
            p->state = READY;
            p->admitted = t;
            p->order = order++;
            printf("t=%d P%d ADMITTED [%d-%d]\n", t, p->pid, address, address + p->size - 1);
        }
        if (expired >= 0) {
            k->jobs[expired].state = READY;
            k->jobs[expired].order = order++;
        }
        if (current < 0) {
            current = front(k, READY);
            used = 0;
            if (current >= 0) k->jobs[current].state = RUNNING;
        }
        if (count == k->count) break;
        if (current < 0) {
            int future = 0;
            for (int i = 0; i < k->count; i++)
                if (k->jobs[i].state == NEW && k->jobs[i].arrival > t) future = 1;
            if (!future) return fail("kernel cannot make progress");
        }
        int pid = current >= 0 ? k->jobs[current].pid : 0;
        if (segments && gantt[segments-1].pid == pid)
            gantt[segments-1].end = t + 1;
        else {
            if (segments == SEGMENTS) return fail("too many Gantt segments");
            gantt[segments++] = (Segment){pid, t, t+1};
        }
        if (current >= 0) { k->jobs[current].remaining--; used++; }
        t++;
    }
    if (count != k->count) return fail("simulation time limit");
    for (int i = 0; i < segments; i++) {
        if (gantt[i].pid) printf("| P%d %d-%d ", gantt[i].pid, gantt[i].start, gantt[i].end);
        else printf("| IDLE %d-%d ", gantt[i].start, gantt[i].end);
    }
    puts("|");
    puts("PID Arrival Admission Completion Blocked");
    for (int i = 0; i < k->count; i++) {
        Job *p = &k->jobs[i];
        printf("P%d %d %d %d %d\n", p->pid, p->arrival, p->admitted, p->complete, p->blocked);
    }
    return show_final_state ? report_final_state(k) : 0;
}

int run_command(int argc, char *argv[])
{
    int show_final_state = argc == 3 && !strcmp(argv[2], "--final-state");
    if (argc != 2 && !show_final_state)
        return fail("usage: minios run FILE [--final-state]");
    FILE *fp = fopen(argv[1], "r");
    if (!fp) return fail("cannot open kernel input");
    Kernel *k = calloc(1, sizeof(*k));
    if (!k) { fclose(fp); return fail("out of memory"); }
    int valid = parse(k, fp);
    fclose(fp);
    int status = valid ? simulate_kernel(k, show_final_state) : fail("invalid kernel input");
    free(k);
    return status;
}
