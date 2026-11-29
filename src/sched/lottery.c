#include <stdio.h>
#include <stdlib.h>
#include "lottery.h"

void run_lottery(Process processes[], int count)
{
    int current_time = 0;
    int completed = 0;

    printf("\n===== LOTTERY SCHEDULING =====\n");

    while (completed < count) {

        /* Arrival time'i gelen process'leri READY yap */
        for (int i = 0; i < count; i++) {

            if (processes[i].state == NEW &&
                processes[i].arrival_time <= current_time) {

                processes[i].ready_since = current_time;

                change_state(&processes[i], READY, current_time);
            }
        }

        /* READY process'lerin ticket toplamını hesapla */
        int total_tickets = 0;

        for (int i = 0; i < count; i++) {

            if (processes[i].state == READY &&
                processes[i].tickets > 0) {

                total_tickets += processes[i].tickets;
            }
        }

        /* Çalışabilecek process yoksa zamanı ilerlet */
        if (total_tickets == 0) {

            int next_arrival = -1;

            for (int i = 0; i < count; i++) {

                if (processes[i].state == NEW) {

                    if (next_arrival == -1 ||
                        processes[i].arrival_time < next_arrival) {

                        next_arrival = processes[i].arrival_time;
                    }
                }
            }

            if (next_arrival == -1) {
                printf("Error: No runnable process with valid tickets.\n");
                break;
            }

            current_time = next_arrival;
            continue;
        }

        /* Rastgele kazanan ticket seç */
        int winning_ticket = (rand() % total_tickets) + 1;

        int cumulative_tickets = 0;
        int winner_index = -1;

        for (int i = 0; i < count; i++) {

            if (processes[i].state == READY &&
                processes[i].tickets > 0) {

                cumulative_tickets += processes[i].tickets;

                if (winning_ticket <= cumulative_tickets) {
                    winner_index = i;
                    break;
                }
            }
        }

        if (winner_index == -1)
            continue;

        /* Kazanan process */
        Process *p = &processes[winner_index];

        /* Waiting time hesapla */
        p->waiting_time += current_time - p->ready_since;

        change_state(p, RUNNING, current_time);

        if (p->first_dispatch == 0)
            p->first_dispatch = current_time;

        printf("\nWinning ticket: %d / %d\n",
               winning_ticket, total_tickets);

        printf("P%d wins with %d tickets\n",
               p->pid, p->tickets);

        printf("t=%d P%d is running for %d units\n",
               current_time, p->pid, p->remaining_time);

        /* Non-preemptive execution */
        current_time += p->remaining_time;

        p->remaining_time = 0;
        p->completion_time = current_time;

        change_state(p, TERMINATED, current_time);

        completed++;
    }

    /* Sonuçlar */
    printf("\n===== LOTTERY RESULTS =====\n");

    double total_waiting = 0;
    double total_turnaround = 0;

    for (int i = 0; i < count; i++) {

        int turnaround =
            processes[i].completion_time -
            processes[i].arrival_time;

        total_waiting += processes[i].waiting_time;
        total_turnaround += turnaround;

        printf("P%d | Tickets: %d | Completion: %d | Waiting: %d | Turnaround: %d\n",
               processes[i].pid,
               processes[i].tickets,
               processes[i].completion_time,
               processes[i].waiting_time,
               turnaround);
    }

    if (count > 0) {

        printf("\nAverage Waiting Time: %.2f\n",
               total_waiting / count);

        printf("Average Turnaround Time: %.2f\n",
               total_turnaround / count);
    }
}
