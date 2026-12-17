#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common/process.h"
#include "common/input.h"
#include "common/simulation.h"
#include "variant/variant.h"
#include "sync/sync.h"
#include "deadlock/deadlock.h"

#define CSV_FILE "results.csv"

static void print_usage(const char *program)
{
    fprintf(stderr,
        "Usage:\n"
        "  %s <workload-file> <FCFS|SJF|SRTF|PRIORITY|RR> [--trace] [--csv]\n"
        "  %s <workload-file> --compare [--csv]\n",
        program, program);
}

static int parse_policy(const char *name, SchedulingPolicy *policy)
{
    if (strcmp(name, "FCFS") == 0)
        *policy = FCFS_POLICY;
    else if (strcmp(name, "SJF") == 0)
        *policy = SJF_POLICY;
    else if (strcmp(name, "SRTF") == 0)
        *policy = SRTF_POLICY;
    else if (strcmp(name, "PRIORITY") == 0)
        *policy = PRIORITY_POLICY;
    else if (strcmp(name, "RR") == 0)
        *policy = RR_POLICY;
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
            printf("| IDLE (%d-%d) ", segment->start_time,
                   segment->end_time);
        else
            printf("| P%d (%d-%d) ", segment->pid,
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

static int write_process_csv(const SimulationResult *result,
                            SchedulingPolicy policy)
{
    FILE *file = fopen(CSV_FILE, "w");

    if (file == NULL) {
        perror("Error opening CSV file");
        return 0;
    }

    fprintf(file,
        "Algorithm,PID,Arrival,Completion,Turnaround,Waiting,Response\n");

    for (int i = 0; i < result->process_count; i++) {
        const ProcessMetrics *pm = &result->process_metrics[i];

        fprintf(file, "%s,%d,%d,%d,%d,%d,%d\n",
                policy_name(policy),
                pm->pid,
                pm->arrival_time,
                pm->completion_time,
                pm->turnaround_time,
                pm->waiting_time,
                pm->response_time);
    }

    if (fclose(file) != 0) {
        perror("Error closing CSV file");
        return 0;
    }

    printf("CSV results saved to %s\n", CSV_FILE);
    return 1;
}

static int write_comparison_csv(const Process processes[],
                               int process_count)
{
    SchedulingPolicy policies[] = {
        FCFS_POLICY,
        SJF_POLICY,
        SRTF_POLICY,
        PRIORITY_POLICY,
        RR_POLICY
    };

    int policy_count = sizeof(policies) / sizeof(policies[0]);

    FILE *file = fopen(CSV_FILE, "w");

    if (file == NULL) {
        perror("Error opening CSV file");
        return 0;
    }

    fprintf(file,
        "Algorithm,AvgTurnaround,AvgWaiting,AvgResponse,"
        "CPUUtilization,Throughput,ContextSwitches\n");

    set_trace_enabled(0);

    for (int i = 0; i < policy_count; i++) {
        SimulationResult result;

        if (!simulate((Process *)processes, process_count,
                      policies[i], 4, &result)) {
            fprintf(stderr, "Error: %s simulation failed.\n",
                    policy_name(policies[i]));
            fclose(file);
            return 0;
        }

        fprintf(file, "%s,%.2f,%.2f,%.2f,%.2f,%.2f,%d\n",
                policy_name(policies[i]),
                result.metrics.average_turnaround,
                result.metrics.average_waiting,
                result.metrics.average_response,
                result.metrics.cpu_utilization,
                result.metrics.throughput,
                result.metrics.context_switches);
    }

    if (fclose(file) != 0) {
        perror("Error closing CSV file");
        return 0;
    }

    printf("Comparison CSV results saved to %s\n", CSV_FILE);
    return 1;
}

static void print_comparison(const Process processes[], int process_count)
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

        if (!simulate((Process *)processes, process_count,
                      policies[i], 4, &result)) {
            fprintf(stderr, "Error: %s simulation failed.\n",
                    policy_name(policies[i]));
            continue;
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
}

int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[1], "variant") == 0)
        return variant_command(argc - 1, argv + 1);
    if (argc > 1 && strcmp(argv[1], "sync") == 0)
        return sync_command(argc - 1, argv + 1);
    if (argc > 1 && strcmp(argv[1], "deadlock") == 0)
        return deadlock_command(argc - 1, argv + 1);

    if (argc < 3 || argc > 5) {
        print_usage(argv[0]);
        return 1;
    }

    Process processes[MAX_PROCESSES];
    int process_count = 0;

    if (!load_processes(argv[1], processes, &process_count,
                        MAX_PROCESSES)) {
        fprintf(stderr, "Error: could not load workload file.\n");
        return 1;
    }

    /* Comparison mode */
    if (strcmp(argv[2], "--compare") == 0) {
        int csv = 0;

        for (int i = 3; i < argc; i++) {
            if (strcmp(argv[i], "--csv") == 0)
                csv = 1;
            else {
                fprintf(stderr, "Error: unknown option '%s'.\n", argv[i]);
                print_usage(argv[0]);
                return 1;
            }
        }

        if (csv) {
            if (!write_comparison_csv(processes, process_count))
                return 1;
        }

        print_comparison(processes, process_count);
        return 0;
    }

    /* Single scheduler mode */
    SchedulingPolicy policy;

    if (!parse_policy(argv[2], &policy)) {
        fprintf(stderr, "Error: unknown scheduling policy '%s'.\n",
                argv[2]);
        print_usage(argv[0]);
        return 1;
    }

    int trace = 0;
    int csv = 0;

    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "--trace") == 0)
            trace = 1;
        else if (strcmp(argv[i], "--csv") == 0)
            csv = 1;
        else {
            fprintf(stderr, "Error: unknown option '%s'.\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    set_trace_enabled(trace);

    SimulationResult result;

    if (!simulate(processes, process_count, policy, 4, &result)) {
        fprintf(stderr, "Error: simulation failed.\n");
        return 1;
    }

    print_results(&result, policy);

    if (csv) {
        if (!write_process_csv(&result, policy))
            return 1;
    }

    return 0;
}
