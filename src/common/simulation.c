#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <stdlib.h>
#include "simulation.h"
#include "gen.h"

#define RR_QUANTUM 4
#define MAX_SIMULATION_TIME 10000000

static uint32_t lottery_seed = 1;

void set_scheduler_seed(uint32_t seed)
{
    lottery_seed = seed;
}

static void initialize_result(SimulationResult *result)
{
    memset(result, 0, sizeof(*result));
}

static int add_gantt_segment(SimulationResult *result, int pid, int start, int end)
{
    if (result == NULL || end <= start)
        return 0;

    if (result->segment_count > 0) {
        GanttSegment *last =
            &result->segments[result->segment_count - 1];

        if (last->pid == pid && last->end_time == start) {
            last->end_time = end;
            return 1;
        }
    }

    if (result->segment_count >= MAX_GANTT_SEGMENTS)
        return 0;

    GanttSegment *segment =
        &result->segments[result->segment_count++];

    segment->pid = pid;
    segment->start_time = start;
    segment->end_time = end;

    return 1;
}


static int all_terminated(Process processes[], int count)
{
    for (int i = 0; i < count; i++) {
        if (processes[i].state != TERMINATED)
            return 0;
    }

    return 1;
}

/* Tie-breaking: earlier READY entry, then lower PID. */
static int better_tie(Process *a, Process *b)
{
    if (b == NULL)
        return 1;

    if (a->ready_since != b->ready_since)
        return a->ready_since < b->ready_since;

    return a->pid < b->pid;
}

static int effective_priority(const Process *p, int aging)
{
    int bonus = aging > 0 ? p->waiting_time / aging : 0;
    return bonus >= p->original_priority ? 0 : p->original_priority - bonus;
}

static int compare_pid(const void *a, const void *b)
{
    const Process *p = a;
    const Process *q = b;
    return (p->pid > q->pid) - (p->pid < q->pid);
}

/* Selection functions are independent policies used by one simulation loop. */
typedef int (*PolicyOrder)(Process *, Process *, int, int);

static int fcfs_order(Process *a, Process *b, int aging, int time)
{
    (void)aging; (void)time;
    return better_tie(a, b);
}

static int shortest_order(Process *a, Process *b, int aging, int time)
{
    (void)aging; (void)time;
    if (a->remaining_time != b->remaining_time)
        return a->remaining_time < b->remaining_time;
    return better_tie(a, b);
}

static int priority_order(Process *a, Process *b, int aging, int time)
{
    (void)time;
    int x = effective_priority(a, aging), y = effective_priority(b, aging);
    return x != y ? x < y : better_tie(a, b);
}

/* HRN: compare (wait + burst) / burst by integer cross-products. */
static int hrn_order(Process *a, Process *b, int aging, int time)
{
    (void)aging;
    int64_t x = ((int64_t)time - a->ready_since + a->remaining_time)
                * b->remaining_time;
    int64_t y = ((int64_t)time - b->ready_since + b->remaining_time)
                * a->remaining_time;
    return x != y ? x > y : better_tie(a, b);
}

static int select_ready(Process processes[], int count,
                       SchedulingPolicy policy, int aging, int time)
{
    static const PolicyOrder order[] = {
        [FCFS_POLICY] = fcfs_order,
        [SJF_POLICY] = shortest_order,
        [SRTF_POLICY] = shortest_order,
        [PRIORITY_POLICY] = priority_order,
        [HRN_POLICY] = hrn_order
    };
    PolicyOrder pick = order[policy];
    int best = -1;
    for (int i = 0; i < count; i++)
        if (processes[i].state == READY &&
            (best < 0 || pick(&processes[i], &processes[best], aging, time)))
            best = i;
    return best;
}

/* RR uses the order in which processes entered READY. */
static int select_rr(Process processes[], int count,
                     unsigned long long ready_order[])
{
    int best = -1;

    for (int i = 0; i < count; i++) {
        if (processes[i].state != READY)
            continue;

        if (best == -1 ||
            ready_order[i] < ready_order[best] ||
            (ready_order[i] == ready_order[best] &&
             processes[i].pid < processes[best].pid)) {
            best = i;
        }
    }

    return best;
}

/* The assignment's reproducible generator is used only at dispatch. */
static int select_lottery(Process processes[], int count)
{
    unsigned total = 0;
    for (int i = 0; i < count; i++)
        if (processes[i].state == READY)
            total += (unsigned)processes[i].tickets;
    if (!total)
        return -1;
    unsigned draw = gen_next(total);
    unsigned sum = 0;
    for (int i = 0; i < count; i++) {
        if (processes[i].state != READY)
            continue;
        sum += (unsigned)processes[i].tickets;
        if (draw < sum)
            return i;
    }
    return -1;
}

static int simulate_internal(Process processes[], int process_count,
                            SchedulingPolicy policy, int quantum,
                            int switch_cost, int aging, SimulationResult *result)
{
    Process sim[MAX_PROCESSES];
    int io_pending[MAX_PROCESSES] = {0};
    int io_finish[MAX_PROCESSES] = {0};
    unsigned long long ready_order[MAX_PROCESSES] = {0};
    unsigned long long order_counter = 0;

    int current = -1;
    int rr_used = 0;
    int time = 0;
    int cpu_busy = 0;
    int last_pid = -1;
    int context_switches = 0;
    int switch_remaining = 0;
    int switching = 0;

    if (process_count <= 0 || process_count > MAX_PROCESSES)
        return 0;

    if (processes == NULL || result == NULL)
        return 0;

    if (policy < FCFS_POLICY || policy > HRN_POLICY)
        return 0;

    if (quantum <= 0 || switch_cost < 0 || aging < 0)
        return 0;

    if (policy != RR_POLICY && policy != LOTTERY_POLICY)
        quantum = RR_QUANTUM;
    if (policy == LOTTERY_POLICY)
        gen_seed(lottery_seed);

    memcpy(sim, processes, sizeof(Process) * (size_t)process_count);
    qsort(sim, (size_t)process_count, sizeof(sim[0]), compare_pid);

    for (int i = 0; i < process_count; i++) {
        if (sim[i].arrival_time < 0 ||
            sim[i].burst_count <= 0 ||
            sim[i].burst_count > MAX_BURSTS ||
            (sim[i].burst_count % 2) == 0)
            return 0;

        for (int b = 0; b < sim[i].burst_count; b++) {
            if (sim[i].bursts[b] <= 0)
                return 0;
        }

        sim[i].tickets = sim[i].original_priority < 10 ? 10 - sim[i].original_priority : 1;
        sim[i].state = NEW;
        sim[i].completion_time = 0;
        sim[i].first_dispatch = -1;
        sim[i].waiting_time = 0;
        sim[i].current_burst_index = 0;
        sim[i].remaining_time = sim[i].bursts[0];
        sim[i].ready_since = sim[i].arrival_time;
    }

    initialize_result(result);


    while (!all_terminated(sim, process_count)) {
        if (time >= MAX_SIMULATION_TIME)
            return 0;

        /* New arrivals and completed I/O enter READY together in PID order. */
        for (int i = 0; i < process_count; i++) {
            if (sim[i].state == NEW && sim[i].arrival_time <= time) {
                change_state(&sim[i], READY, time);
            } else if (io_pending[i] && io_finish[i] <= time) {
                io_pending[i] = 0;
                change_state(&sim[i], READY, time);
                sim[i].remaining_time =
                    sim[i].bursts[sim[i].current_burst_index];
            } else {
                continue;
            }
            sim[i].ready_since = time;
            ready_order[i] = order_counter++;
        }

        /* CPU burst completed. */
        if (current != -1 && sim[current].state == RUNNING &&
            sim[current].remaining_time == 0) {
            sim[current].current_burst_index++;

            if (sim[current].current_burst_index >=
                sim[current].burst_count) {
                change_state(&sim[current], TERMINATED, time);
                sim[current].completion_time = time;
                current = -1;
                rr_used = 0;
            } else {
                /* Next burst is I/O. */
                int io_duration =
                    sim[current].bursts[
                        sim[current].current_burst_index];

                sim[current].current_burst_index++;

                change_state(&sim[current], WAITING, time);
                io_pending[current] = 1;
                if (io_duration > INT_MAX - time)
                    return 0;
                io_finish[current] = time + io_duration;

                current = -1;
                rr_used = 0;
            }
        }
        if (all_terminated(sim, process_count))
            break;

        /* Keep the selected process READY during context-switch overhead. */
        if (switch_remaining > 0) {
            if (!add_gantt_segment(result, 0, time, time + 1))
                return 0;
            for (int i = 0; i < process_count; i++)
                if (sim[i].state == READY)
                    sim[i].waiting_time++;
            switch_remaining--;
            time++;
            continue;
        }

        if (!switching) {
            /* RR quantum expired: place the running process at queue tail. */
            if ((policy == RR_POLICY || policy == LOTTERY_POLICY) && current != -1 && rr_used >= quantum) {
                change_state(&sim[current], READY, time);
                sim[current].ready_since = time;
                ready_order[current] = order_counter++;
                current = -1;
                rr_used = 0;
            }

            /* Preemptive policies reconsider the running process each tick. */
            if (policy == SRTF_POLICY || policy == PRIORITY_POLICY) {
                int best_ready = select_ready(sim, process_count, policy, aging, time);

                if (current == -1) {
                    current = best_ready;
                } else if (best_ready != -1) {
                    int should_preempt = 0;

                    if (policy == SRTF_POLICY) {
                        should_preempt =
                            sim[best_ready].remaining_time <
                            sim[current].remaining_time;
                    } else {
                        should_preempt =
                            effective_priority(&sim[best_ready], aging) <
                            effective_priority(&sim[current], aging);
                    }

                    if (should_preempt) {
                        change_state(&sim[current], READY, time);
                        sim[current].ready_since = time;
                        ready_order[current] = order_counter++;
                        current = best_ready;
                    }
                }
            } else if (current == -1) {
                if (policy == LOTTERY_POLICY)
                    current = select_lottery(sim, process_count);
                else if (policy == RR_POLICY)
                    current = select_rr(sim, process_count, ready_order);
                else
                    current = select_ready(sim, process_count, policy, aging, time);
            }

        }

        /* Count changes between processes, and charge overhead before dispatch. */
        if (current != -1 && sim[current].state == READY && !switching &&
            last_pid != -1 && last_pid != sim[current].pid) {
            context_switches++;
            last_pid = sim[current].pid;
            if (switch_cost > 0) {
                switching = 1;
                switch_remaining = switch_cost;
                /* Charge the first idle tick now; later ticks admit arrivals. */
                if (!add_gantt_segment(result, 0, time, time + 1))
                    return 0;
                for (int i = 0; i < process_count; i++)
                    if (sim[i].state == READY)
                        sim[i].waiting_time++;
                switch_remaining--;
                time++;
                continue;
            }
        }
        switching = 0;

        /* Dispatch selected process. */
        if (current != -1 && sim[current].state == READY) {
            change_state(&sim[current], RUNNING, time);

            if (sim[current].first_dispatch == -1)
                sim[current].first_dispatch = time;

            rr_used = 0;
        }

        if (current == -1) {
            /* CPU is idle for this tick. */
            if (!add_gantt_segment(result, 0, time, time + 1))
                return 0;

            for (int i = 0; i < process_count; i++) {
                if (sim[i].state == READY)
                    sim[i].waiting_time++;
            }

            time++;
            continue;
        }

        /* Record CPU execution. PID 0 represents IDLE. */
        if (!add_gantt_segment(result, sim[current].pid,
                              time, time + 1))
            return 0;

        last_pid = sim[current].pid;

        /* READY processes accumulate waiting time. */
        for (int i = 0; i < process_count; i++) {
            if (sim[i].state == READY)
                sim[i].waiting_time++;
        }

        sim[current].remaining_time--;
        cpu_busy++;
        rr_used++;

        time++;


    }

    /* Calculate metrics. */
    {
        double total_turnaround = 0.0;
        double total_waiting = 0.0;
        double total_response = 0.0;

        result->process_count = process_count;

        for (int i = 0; i < process_count; i++) {
            int turnaround =
                sim[i].completion_time - sim[i].arrival_time;

            int response =
                sim[i].first_dispatch - sim[i].arrival_time;

            result->process_metrics[i].pid = sim[i].pid;
            result->process_metrics[i].pid_prefixed = sim[i].pid_prefixed;
            result->process_metrics[i].arrival_time =
                sim[i].arrival_time;
            result->process_metrics[i].completion_time =
                sim[i].completion_time;
            result->process_metrics[i].turnaround_time =
                turnaround;
            result->process_metrics[i].waiting_time =
                sim[i].waiting_time;
            result->process_metrics[i].response_time =
                response;

            total_turnaround += turnaround;
            total_waiting += sim[i].waiting_time;
            total_response += response;
        }

        result->metrics.average_turnaround =
            total_turnaround / process_count;

        result->metrics.average_waiting =
            total_waiting / process_count;

        result->metrics.average_response =
            total_response / process_count;

        result->metrics.cpu_utilization =
            time > 0 ? ((double)cpu_busy / time) * 100.0 : 0.0;

        result->metrics.throughput =
            time > 0 ? ((double)process_count * 100.0 / time) : 0.0;

        result->metrics.context_switches = context_switches;
    }


    return 1;
}

int simulate(Process processes[], int process_count,
             SchedulingPolicy policy, int quantum,
             SimulationResult *result)
{
    return simulate_internal(processes, process_count,
                           policy, quantum, 0, 0, result);
}

int simulate_with_options(Process processes[], int process_count,
                          SchedulingPolicy policy, int quantum,
                          int switch_cost, int aging, SimulationResult *result)
{
    return simulate_internal(processes, process_count, policy, quantum,
                             switch_cost, aging, result);
}
