
#include <stdio.h>
#include "../common/process.h"

void run_srtf(Process processes[], int count)
{
    if (count <= 0) {
        printf("Invalid process count!\n");
        return;
    }

    int current_time = 0;
    int completed = 0;

    printf("\n===== SRTF SCHEDULING =====\n");

    while (completed < count) {

        int shortest = -1;

        // Find the arrived process with the shortest remaining time
        for (int i = 0; i < count; i++) {

            if (processes[i].state == NEW &&
                processes[i].arrival_time <= current_time) {

                processes[i].ready_since = processes[i].arrival_time;
                change_state(&processes[i], READY, current_time);
            }

            if (processes[i].state == READY ||
                processes[i].state == RUNNING) {

                if (shortest == -1 ||
                    processes[i].remaining_time <
                    processes[shortest].remaining_time) {

                    shortest = i;
                }
            }
        }

        // If no process is ready, advance time
        if (shortest == -1) {
            current_time++;
            continue;
        }

        Process *p = &processes[shortest];

        // Preempt the currently running process if necessary
        for (int i = 0; i < count; i++) {
            if (i != shortest &&
                processes[i].state == RUNNING) {

                change_state(&processes[i], READY, current_time);
                processes[i].ready_since = current_time;
            }
        }

        if (p->state == READY) {
            p->waiting_time += current_time - p->ready_since;
            change_state(p, RUNNING, current_time);
        }

        printf("t=%d P%d is running\n", current_time, p->pid);

        p->remaining_time--;
        current_time++;

        if (p->remaining_time == 0) {
            p->completion_time = current_time;
            change_state(p, TERMINATED, current_time);
            completed++;
        }
    }

    printf("\n===== SRTF RESULTS =====\n");

    for (int i = 0; i < count; i++) {
        printf("P%d | Completion: %d | Waiting: %d\n",
               processes[i].pid,
               processes[i].completion_time,
               processes[i].waiting_time);
    }
}
