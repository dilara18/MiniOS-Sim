#include <stdio.h>
#include "process.h"

static int trace_enabled = 0;

void set_trace_enabled(int enabled)
{
    trace_enabled = enabled;
}

const char *state_name(ProcessState state)
{
    switch (state) {
        case NEW: return "NEW";
        case READY: return "READY";
        case RUNNING: return "RUNNING";
        case WAITING: return "WAITING";
        case TERMINATED: return "TERMINATED";
        default: return "UNKNOWN";
    }
}

int change_state(Process *p, ProcessState new_state, int tick)
{
    if (p == NULL)
        return 0;

    ProcessState old_state = p->state;
    int valid = 0;

    switch (old_state) {
        case NEW:
            valid = (new_state == READY);
            break;

        case READY:
            valid = (new_state == RUNNING);
            break;

        case RUNNING:
            valid = (new_state == READY ||
                     new_state == WAITING ||
                     new_state == TERMINATED);
            break;

        case WAITING:
            valid = (new_state == READY);
            break;

        case TERMINATED:
            valid = 0;
            break;
    }

    if (!valid)
        return 0;

    p->state = new_state;

    if (trace_enabled) {
        printf("t=%d P%d %s -> %s\n",
               tick,
               p->pid,
               state_name(old_state),
               state_name(new_state));
    }

    return 1;
}
