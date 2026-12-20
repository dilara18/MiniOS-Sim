#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

#include "common/process.h"
#include "common/input.h"
#include "common/simulation.h"
#include "variant/variant.h"
#include "sync/sync.h"
#include "deadlock/deadlock.h"
#include "mem/mem.h"
#include "run/run.h"

static void print_usage(const char *program)
{
    fprintf(stderr, "Usage: %s sched -a fcfs|sjf|srtf|prio|rr|lottery|hrn "
            "[-q Q] [--seed S] [-c C] [--aging N] [--trace] [--csv] FILE "
            "or %s sched --compare [-q Q] FILE\n", program, program);
}

static int parse_policy(const char *name, SchedulingPolicy *policy)
{
    if ((strcmp(name, "FCFS") == 0 || strcmp(name, "fcfs") == 0))
        *policy = FCFS_POLICY;
    else if ((strcmp(name, "SJF") == 0 || strcmp(name, "sjf") == 0))
        *policy = SJF_POLICY;
    else if ((strcmp(name, "SRTF") == 0 || strcmp(name, "srtf") == 0))
        *policy = SRTF_POLICY;
    else if ((strcmp(name, "PRIORITY") == 0 || strcmp(name, "prio") == 0))
        *policy = PRIORITY_POLICY;
    else if ((strcmp(name, "RR") == 0 || strcmp(name, "rr") == 0))
        *policy = RR_POLICY;
    else if (strcmp(name, "lottery") == 0)
        *policy = LOTTERY_POLICY;
    else if (strcmp(name, "hrn") == 0)
        *policy = HRN_POLICY;
    else
        return 0;

    return 1;
}

static const char *policy_name(SchedulingPolicy policy)
{
    switch (policy) {
        case FCFS_POLICY: return "FCFS";
        case SJF_POLICY: return "SJF";
        case SRTF_POLICY: return "SRTF";
        case PRIORITY_POLICY: return "PRIORITY";
        case RR_POLICY: return "RR";
        case LOTTERY_POLICY: return "LOTTERY";
        case HRN_POLICY: return "HRN";
        default: return "UNKNOWN";
    }
}

static void print_results(const SimulationResult *result,
                         SchedulingPolicy policy)
{
    printf("\n========== %s RESULTS ==========\n", policy_name(policy));

    printf("\nGantt Chart:\n");
    for (int i = 0; i < result->segment_count; i++) {
        const GanttSegment *segment = &result->segments[i];

        if (segment->pid == 0)
            printf("| IDLE %d-%d ", segment->start_time,
                   segment->end_time);
        else
            printf("| P%d %d-%d ", segment->pid,
                   segment->start_time, segment->end_time);
    }
    printf("|\n");

    printf("\nProcess Metrics:\n");
    printf("--------------------------------------------------------------------------\n");
    printf("%-6s %-8s %-12s %-12s %-10s %-10s\n",
           "PID", "Arrival", "Completion", "Turnaround",
           "Waiting", "Response");
    printf("--------------------------------------------------------------------------\n");

    for (int i = 0; i < result->process_count; i++) {
        const ProcessMetrics *pm = &result->process_metrics[i];

        printf("P%-5d %-8d %-12d %-12d %-10d %-10d\n",
               pm->pid,
               pm->arrival_time,
               pm->completion_time,
               pm->turnaround_time,
               pm->waiting_time,
               pm->response_time);
    }

    printf("--------------------------------------------------------------------------\n");

    printf("\nAverage Turnaround Time: %.2f\n",
           result->metrics.average_turnaround);
    printf("Average Waiting Time:    %.2f\n",
           result->metrics.average_waiting);
    printf("Average Response Time:   %.2f\n",
           result->metrics.average_response);
    printf("CPU Utilization:         %.2f%%\n",
           result->metrics.cpu_utilization);
    printf("Throughput:              %.2f processes/100 ticks\n",
           result->metrics.throughput);
    printf("Context Switches:        %d\n",
           result->metrics.context_switches);
}

static void print_csv(const SimulationResult *result)
{
    puts("pid,arrival,completion,turnaround,waiting,response");
    for (int i = 0; i < result->process_count; i++) {
        const ProcessMetrics *pm = &result->process_metrics[i];
        printf("%s%d,%d,%d,%d,%d,%d\n", pm->pid_prefixed ? "P" : "", pm->pid, pm->arrival_time,
               pm->completion_time, pm->turnaround_time,
               pm->waiting_time, pm->response_time);
    }
}

static int print_comparison(Process processes[], int process_count,
                            int quantum, int cost, int aging)
{
    SchedulingPolicy policies[] = {
        FCFS_POLICY,
        SJF_POLICY,
        SRTF_POLICY,
        PRIORITY_POLICY,
        RR_POLICY
    };

    int policy_count = sizeof(policies) / sizeof(policies[0]);

    set_trace_enabled(0);

    printf("\n========== SCHEDULER COMPARISON ==========\n");
    printf("%-12s %-12s %-12s %-12s %-12s %-12s %-12s\n",
           "Algorithm", "Avg TAT", "Avg Wait", "Avg Resp",
           "CPU %", "Throughput", "CS");
    printf("-------------------------------------------------------------------------\n");

    for (int i = 0; i < policy_count; i++) {
        SimulationResult result;

        if (!simulate_with_options(processes, process_count,
                      policies[i], quantum, cost, aging, &result)) {
            fprintf(stderr, "Error: %s simulation failed.\n",
                    policy_name(policies[i]));
            return 1;
        }

        printf("%-12s %-12.2f %-12.2f %-12.2f %-12.2f %-12.2f %-12d\n",
               policy_name(policies[i]),
               result.metrics.average_turnaround,
               result.metrics.average_waiting,
               result.metrics.average_response,
               result.metrics.cpu_utilization,
               result.metrics.throughput,
               result.metrics.context_switches);
    }

    printf("-------------------------------------------------------------------------\n");
    return 0;
}

static int parse_number(const char *arg, int minimum, int *out)
{
    char *end;
    errno = 0;
    long value = strtol(arg, &end, 10);
    if (errno || end == arg || *end || value < minimum || value > INT_MAX)
        return 0;
    *out = (int)value;
    return 1;
}

int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[1], "run") == 0)
        return run_command(argc - 1, argv + 1);
    if (argc > 1 && strcmp(argv[1], "fs") == 0) {
        fprintf(stderr, "not implemented\n");
        return 1;
    }
    if (argc > 1 && strcmp(argv[1], "mem") == 0)
        return mem_command(argc - 1, argv + 1);
    if (argc > 1 && strcmp(argv[1], "variant") == 0)
        return variant_command(argc - 1, argv + 1);
    if (argc > 1 && strcmp(argv[1], "sync") == 0)
        return sync_command(argc - 1, argv + 1);
    if (argc > 1 && strcmp(argv[1], "deadlock") == 0)
        return deadlock_command(argc - 1, argv + 1);

    int quantum = 4, cost = 0, aging = 0;
    uint32_t seed = 1;
    int trace = 0, csv = 0, compare = 0, has_policy = 0;
    SchedulingPolicy policy = FCFS_POLICY;
    const char *file = NULL;
    int start = 2;

    if (argc < 3)
        goto bad_args;
    if (strcmp(argv[1], "sched") != 0) {
        /* Accept the original positional command as an alias. */
        file = argv[1];
        if (strcmp(argv[2], "--compare") == 0)
            compare = 1;
        else if (parse_policy(argv[2], &policy))
            has_policy = 1;
        else
            goto bad_args;
        start = 3;
    }

    for (int i = start; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-a") == 0) {
            if (++i >= argc || has_policy)
                goto bad_args;
            if (!strcmp(argv[i], "mlfq")) {
                fprintf(stderr, "not implemented\n");
                return 1;
            }
            if (!parse_policy(argv[i], &policy))
                goto bad_args;
            has_policy = 1;
        } else if (strcmp(arg, "--compare") == 0) {
            compare = 1;
        } else if (strcmp(arg, "-q") == 0) {
            if (++i >= argc || !parse_number(argv[i], 1, &quantum))
                goto bad_args;
        } else if (strcmp(arg, "--seed") == 0) {
            if (++i >= argc || argv[i][0] == '-')
                goto bad_args;
            char *end;
            errno = 0;
            unsigned long long value = strtoull(argv[i], &end, 10);
            if (errno || end == argv[i] || *end || value > UINT32_MAX)
                goto bad_args;
            seed = (uint32_t)value;
        } else if (strcmp(arg, "-c") == 0) {
            if (++i >= argc || !parse_number(argv[i], 0, &cost))
                goto bad_args;
        } else if (strcmp(arg, "--aging") == 0) {
            if (++i >= argc || !parse_number(argv[i], 1, &aging))
                goto bad_args;
        } else if (strcmp(arg, "--trace") == 0) {
            trace = 1;
        } else if (strcmp(arg, "--csv") == 0) {
            csv = 1;
        } else if (arg[0] != '-' && file == NULL) {
            file = arg;
        } else {
            goto bad_args;
        }
    }

    if (file == NULL || compare == has_policy || (compare && (trace || csv)))
        goto bad_args;

    Process processes[MAX_PROCESSES];
    int count = 0;
    if (!load_processes(file, processes, &count, MAX_PROCESSES))
        return 1;

    if (compare)
        return print_comparison(processes, count, quantum, cost, aging);

    set_scheduler_seed((uint32_t)seed);
    set_trace_enabled(trace && !csv);
    SimulationResult result;
    if (!simulate_with_options(processes, count, policy, quantum, cost,
                               aging, &result)) {
        fprintf(stderr, "Error: simulation failed.\n");
        return 1;
    }
    if (csv)
        print_csv(&result);
    else
        print_results(&result, policy);
    return 0;

bad_args:
    print_usage(argv[0]);
    return 1;
}
