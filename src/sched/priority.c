
#include <stdio.h>
#include "../common/process.h"

#define AGING_INTERVAL 3

/* Calculate effective priority using aging.
   Lower priority number means higher priority. */
static int effective_priority(Process *p, int current_time)
{
    int total_waiting = p->waiting_time;

    if (p->state == READY)
        total_waiting += current_time - p->ready_since;

    return p->priority - (total_waiting / AGING_INTERVAL);
}

/* Compare two processes.
   Lower effective priority wins.
   Ties are resolved by ready time, then PID. */
static int better_process(Process *candidate, Process *current,
                         int current_time)
{
    int candidate_priority =
        effective_priority(candidate, current_time);

    int current_priority =
        effective_priority(current, current_time);

    if (candidate_priority != current_priority)
        return candidate_priority < current_priority;

    if (candidate->ready_since != current->ready_since)
        return candidate->ready_since < current->ready_since;

    return candidate->pid < current->pid;
}

void run_priority(Process processes[], int count)
{
    if (count <= 0) {
        printf("Invalid process count!\n");
        return;
    }

    int current_time = 0;
    int completed = 0;

    printf("\n===== PREEMPTIVE PRIORITY SCHEDULING =====\n");

    while (completed < count) {

        /* Admit newly arrived processes. */
        for (int i = 0; i < count; i++) {
            if (processes[i].state == NEW &&
                processes[i].arrival_time <= current_time) {

                processes[i].ready_since = current_time;
                change_state(&processes[i], READY, current_time);
            }
        }

        /* Select the highest-priority ready/running process. */
        int selected = -1;

        for (int i = 0; i < count; i++) {
            if (processes[i].state == READY ||
                processes[i].state == RUNNING) {

                if (selected == -1 ||
                    better_process(&processes[i],
                                 &processes[selected],
                                 current_time)) {
                    selected = i;
                }
            }
        }

        /* CPU idle if no process is ready. */
        if (selected == -1) {
            current_time++;
            continue;
        }

        /* Preempt the currently running process if necessary. */
        for (int i = 0; i < count; i++) {
            if (processes[i].state == RUNNING &&
                i != selected) {

                processes[i].ready_since = current_time;
                change_state(&processes[i], READY, current_time);
            }
        }

        Process *p = &processes[selected];

        /* Dispatch selected process. */
        if (p->state == READY) {
            p->waiting_time += current_time - p->ready_since;
            change_state(p, RUNNING, current_time);
        }

        printf("t=%d P%d is running\n", current_time, p->pid);

        /* Execute one CPU tick. */
        p->remaining_time--;
        current_time++;

        /* Check completion. */
        if (p->remaining_time <= 0) {
            p->remaining_time = 0;
            p->completion_time = current_time;

            change_state(p, TERMINATED, current_time);
            completed++;
        }
    }

    printf("\n===== PRIORITY RESULTS =====\n");

    for (int i = 0; i < count; i++) {
        printf("P%d | Completion: %d | Waiting: %d\n",
               processes[i].pid,
               processes[i].completion_time,
               processes[i].waiting_time);
    }
}
