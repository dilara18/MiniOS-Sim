#include <stdio.h>
#include "fcfs.h"
#include "ready_queue.h"

static void admit_arrivals(Process processes[], int count,
                          ReadyQueue *queue, int current_time)
{
    for (int i = 0; i < count; i++) {
        if (processes[i].state == NEW &&
            processes[i].arrival_time <= current_time) {

            processes[i].ready_since = processes[i].arrival_time;

            change_state(&processes[i], READY, current_time);
            enqueue(queue, &processes[i]);
        }
    }
}

void fcfs_schedule(Process processes[], int count)
{
    ReadyQueue queue;
    init_queue(&queue);

    int current_time = 0;
    int completed = 0;

    printf("\n===== FCFS SCHEDULING =====\n");

    while (completed < count) {

        admit_arrivals(processes, count, &queue, current_time);

        if (is_empty(&queue)) {
            current_time++;
            continue;
        }

        Process *p = dequeue(&queue);

        p->waiting_time += current_time - p->ready_since;

        change_state(p, RUNNING, current_time);

        if (p->first_dispatch == 0)
            p->first_dispatch = current_time;

        printf("t=%d P%d is running for %d units\n",
               current_time, p->pid, p->remaining_time);

        while (p->remaining_time > 0) {
            p->remaining_time--;
            current_time++;

            admit_arrivals(processes, count, &queue, current_time);
        }

        p->completion_time = current_time;

        change_state(p, TERMINATED, current_time);

        completed++;
    }

    printf("\n===== FCFS RESULTS =====\n");

    for (int i = 0; i < count; i++) {
        printf("P%d | Completion: %d | Waiting: %d\n",
               processes[i].pid,
               processes[i].completion_time,
               processes[i].waiting_time);
    }
}
