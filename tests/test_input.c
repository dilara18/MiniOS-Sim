#include <stdio.h>
#include "../src/common/input.h"

int main(void)
{
    Process processes[10];
    int count = 0;

    if (!load_processes("tests/sched-io.txt", processes, &count, 10)) {
        return 1;
    }

    printf("Loaded processes: %d\n", count);

    for (int i = 0; i < count; i++) {
        printf("PID: %d | Arrival: %d | Priority: %d | Bursts:",
               processes[i].pid,
               processes[i].arrival_time,
               processes[i].priority);

        for (int j = 0; j < processes[i].burst_count; j++) {
            printf(" %d", processes[i].bursts[j]);
        }

        printf("\n");
    }

    return 0;
}
