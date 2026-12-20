
#ifndef PROCESS_H
#define PROCESS_H

#define MAX_BURSTS 32

typedef enum {
    NEW,
    READY,
    RUNNING,
    WAITING,
    TERMINATED
} ProcessState;

typedef struct {
    int pid;
    int pid_prefixed;
    ProcessState state;

    int priority;
    int original_priority;
    int tickets;

    int arrival_time;
    int completion_time;
    int first_dispatch;

    int bursts[MAX_BURSTS];
    int burst_count;
    int current_burst_index;

    int remaining_time;
    int waiting_time;
    int ready_since;

} Process;

const char *state_name(ProcessState state);
int change_state(Process *p, ProcessState new_state, int tick);
void set_trace_enabled(int enabled);

#endif
