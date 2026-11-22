
#include <stdio.h>
#include "../common/process.h"

void run_sjf(Process processes[], int count)
{
    int completed[count];

    for (int i = 0; i < count; i++) {
        completed[i] = 0;
    }

    int current_time = 0;
    int finished = 0;

    printf("\n===== SJF SCHEDULING =====\n");

    while (finished < count) {

        // Gelen surecleri READY durumuna getir
        for (int i = 0; i < count; i++) {

            if (!completed[i] &&
                processes[i].state == NEW &&
                processes[i].arrival_time <= current_time) {

                processes[i].ready_since =
                    processes[i].arrival_time;

                change_state(&processes[i], READY,
                             current_time);
            }
        }

        // En kisa calisma sureli sureci sec
        int shortest = -1;

        for (int i = 0; i < count; i++) {

            if (!completed[i] &&
                processes[i].state == READY) {

                if (shortest == -1 ||
                    processes[i].remaining_time <
                    processes[shortest].remaining_time) {

                    shortest = i;
                }
            }
        }

        // Calisacak surec yoksa sonraki gelis zamanina git
        if (shortest == -1) {

            int next_arrival = -1;

            for (int i = 0; i < count; i++) {

                if (!completed[i] &&
                    processes[i].state == NEW) {

                    if (next_arrival == -1 ||
                        processes[i].arrival_time <
                        next_arrival) {

                        next_arrival =
                            processes[i].arrival_time;
                    }
                }
            }

            if (next_arrival == -1)
                break;

            current_time = next_arrival;
            continue;
        }

        Process *p = &processes[shortest];

        // Bekleme suresini hesapla
        p->waiting_time +=
            current_time - p->ready_since;

        change_state(p, RUNNING, current_time);

        printf("t=%d P%d is running for %d units\n",
               current_time,
               p->pid,
               p->remaining_time);

        // Non-preemptive SJF
        current_time += p->remaining_time;

        p->remaining_time = 0;
        p->completion_time = current_time;

        change_state(p, TERMINATED, current_time);

        completed[shortest] = 1;
        finished++;
    }

    printf("\n===== SJF RESULTS =====\n");

    for (int i = 0; i < count; i++) {

        printf("P%d | Completion: %d | Waiting: %d\n",
               processes[i].pid,
               processes[i].completion_time,
               processes[i].waiting_time);
    }
}
