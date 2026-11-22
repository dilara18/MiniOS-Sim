
#include <stdio.h>
#include "common/process.h"

int main(void)
{
    Process p1 = {
        .pid = 1,
        .state = NEW,
        .priority = 3,
        .arrival_time = 0,
        .remaining_time = 5
    };

    printf("MiniOS-Sim State Transition Test\n\n");

    change_state(&p1, READY, 0);
    change_state(&p1, RUNNING, 1);
    change_state(&p1, WAITING, 3);
    change_state(&p1, READY, 5);
    change_state(&p1, RUNNING, 6);
    change_state(&p1, TERMINATED, 11);

    printf("\nFinal State: %s\n",
           state_name(p1.state));

    return 0;
}
