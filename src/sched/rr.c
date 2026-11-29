
#include <stdio.h>
#include "../common/process.h"
#include "ready_queue.h"

#define TIME_QUANTUM 4

static int admit_arrivals(Process processes[],
                          int count,
                          int current_time,
                          ReadyQueue *queue)
{
    while (1) {
        int next = -1;

        // Gelis zamani en erken olan NEW process'i bul
        for (int i = 0; i < count; i++) {

            if (processes[i].state == NEW &&
                processes[i].arrival_time <= current_time) {

                if (next == -1 ||
                    processes[i].arrival_time <
                    processes[next].arrival_time) {

                    next = i;
                }
            }
        }

        if (next == -1)
            break;

        Process *p = &processes[next];

        p->ready_since = p->arrival_time;

        change_state(p, READY, p->arrival_time);

        if (!enqueue(queue, p)) {
            fprintf(stderr, "Ready Queue is full!\n");
            return 0;
        }
    }

    return 1;
}

void run_rr(Process processes[], int count)
{
    if (count <= 0 || count > MAX_PROCESSES) {
        fprintf(stderr, "Invalid process count!\n");
        return;
    }

    ReadyQueue queue;
    init_queue(&queue);

    int current_time = 0;
    int completed = 0;

    printf("\n===== ROUND ROBIN SCHEDULING =====\n");

    while (completed < count) {

        // Yeni gelen surecleri kuyruga ekle
        if (!admit_arrivals(processes, count,
                            current_time, &queue)) {
            return;
        }

        // Kuyruk bossa sonraki gelis zamanina git
        if (is_empty(&queue)) {

            int next_arrival = -1;

            for (int i = 0; i < count; i++) {

                if (processes[i].state == NEW) {

                    if (next_arrival == -1 ||
                        processes[i].arrival_time < next_arrival) {

                        next_arrival = processes[i].arrival_time;
                    }
                }
            }

            if (next_arrival == -1)
                break;

            current_time = next_arrival;
            continue;
        }

        // Siradaki process'i kuyruktan al
        Process *p = dequeue(&queue);

        // Bekleme suresini hesapla
        p->waiting_time += current_time - p->ready_since;

        change_state(p, RUNNING, current_time);

        // Time Quantum kadar calistir
        int run_time = p->remaining_time;

        if (run_time > TIME_QUANTUM) {
            run_time = TIME_QUANTUM;
        }

        printf("t=%d P%d is running for %d units\n",
               current_time,
               p->pid,
               run_time);

        current_time += run_time;
        p->remaining_time -= run_time;

        // Islem tamamlandiysa
        if (p->remaining_time == 0) {

            p->completion_time = current_time;

            change_state(p, TERMINATED, current_time);

            completed++;

        } else {

            // Calisma sirasinda gelenleri once kuyruga ekle
            if (!admit_arrivals(processes, count,
                                current_time, &queue)) {
                return;
            }

            // Tamamlanmayan process'i READY yap
            p->ready_since = current_time;

            change_state(p, READY, current_time);

            // Kuyrunun sonuna ekle
            if (!enqueue(&queue, p)) {
                fprintf(stderr, "Ready Queue is full!\n");
                return;
            }
        }
    }

    printf("\n===== ROUND ROBIN RESULTS =====\n");

    for (int i = 0; i < count; i++) {

        printf("P%d | Completion: %d | Waiting: %d\n",
               processes[i].pid,
               processes[i].completion_time,
               processes[i].waiting_time);
    }
}
