
#include <stdio.h>
#include "common/process.h"
#include "sched/fcfs.h"
#include "sched/sjf.h"
#include "sched/rr.h"
#include "sched/srtf.h"
#include "sched/priority.h"

int main(void)
{
    Process fcfs_processes[3] = {
        {.pid = 1, .state = NEW, .priority = 3, .arrival_time = 0, .remaining_time = 5},
        {.pid = 2, .state = NEW, .priority = 2, .arrival_time = 1, .remaining_time = 3},
        {.pid = 3, .state = NEW, .priority = 1, .arrival_time = 2, .remaining_time = 4}
    };

    printf("\nMiniOS-Sim FCFS Test\n");
    fcfs_schedule(fcfs_processes, 3);


    Process sjf_processes[3] = {
        {.pid = 1, .state = NEW, .priority = 3, .arrival_time = 0, .remaining_time = 5},
        {.pid = 2, .state = NEW, .priority = 2, .arrival_time = 1, .remaining_time = 3},
        {.pid = 3, .state = NEW, .priority = 1, .arrival_time = 2, .remaining_time = 4}
    };

    printf("\nMiniOS-Sim SJF Test\n");
    run_sjf(sjf_processes, 3);


    Process rr_processes[3] = {
        {.pid = 1, .state = NEW, .priority = 3, .arrival_time = 0, .remaining_time = 5},
        {.pid = 2, .state = NEW, .priority = 2, .arrival_time = 1, .remaining_time = 3},
        {.pid = 3, .state = NEW, .priority = 1, .arrival_time = 2, .remaining_time = 4}
    };

    printf("\nMiniOS-Sim Round Robin Test\n");
    run_rr(rr_processes, 3);


    Process srtf_processes[3] = {
        {.pid = 1, .state = NEW, .priority = 3, .arrival_time = 0, .remaining_time = 5},
        {.pid = 2, .state = NEW, .priority = 2, .arrival_time = 1, .remaining_time = 3},
        {.pid = 3, .state = NEW, .priority = 1, .arrival_time = 2, .remaining_time = 4}
    };

    printf("\nMiniOS-Sim SRTF Test\n");
    run_srtf(srtf_processes, 3);


    Process priority_processes[3] = {
        {.pid = 1, .state = NEW, .priority = 3, .arrival_time = 0, .remaining_time = 5},
        {.pid = 2, .state = NEW, .priority = 2, .arrival_time = 1, .remaining_time = 3},
        {.pid = 3, .state = NEW, .priority = 1, .arrival_time = 2, .remaining_time = 4}
    };

    printf("\nMiniOS-Sim Priority Scheduling Test\n");
    run_priority(priority_processes, 3);

    return 0;
}
