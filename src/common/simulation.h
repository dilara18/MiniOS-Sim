#ifndef SIMULATION_H
#define SIMULATION_H

#include "process.h"
#include <stdint.h>

#define MAX_PROCESSES 100
#define MAX_GANTT_SEGMENTS 10000

typedef enum {
    FCFS_POLICY,
    SJF_POLICY,
    SRTF_POLICY,
    PRIORITY_POLICY,
    RR_POLICY,
    LOTTERY_POLICY,
    HRN_POLICY
} SchedulingPolicy;

typedef struct {
    int pid;
    int start_time;
    int end_time;
} GanttSegment;

typedef struct {
    int pid;
    int pid_prefixed;
    int arrival_time;
    int completion_time;
    int turnaround_time;
    int waiting_time;
    int response_time;
} ProcessMetrics;

typedef struct {
    double average_turnaround;
    double average_waiting;
    double average_response;
    double cpu_utilization;
    double throughput;
    int context_switches;
} SimulationMetrics;

typedef struct {
    GanttSegment segments[MAX_GANTT_SEGMENTS];
    int segment_count;

    ProcessMetrics process_metrics[MAX_PROCESSES];
    int process_count;

    SimulationMetrics metrics;
} SimulationResult;

int simulate(Process processes[],
             int process_count,
             SchedulingPolicy policy,
             int quantum,
             SimulationResult *result);

int simulate_with_options(Process processes[], int process_count,
                          SchedulingPolicy policy, int quantum,
                          int switch_cost, int aging, SimulationResult *result);

void set_scheduler_seed(uint32_t seed);

#endif
