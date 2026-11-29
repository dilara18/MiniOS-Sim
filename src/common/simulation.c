#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "simulation.h"

#define AGING_INTERVAL 3
#define RR_QUANTUM 4
#define MAX_SIMULATION_TIME 10000000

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

/* Tie-breaking: earlier ready time, then earlier arrival, then lower PID. */
static int better_tie(Process *a, Process *b)
{
    if (b == NULL)
        return 1;

    if (a->ready_since != b->ready_since)
        return a->ready_since < b->ready_since;

    if (a->arrival_time != b->arrival_time)
        return a->arrival_time < b->arrival_time;

    return a->pid < b->pid;
}

static int effective_priority(Process *p)
{
    int age_bonus = p->waiting_time / AGING_INTERVAL;
    return p->priority - age_bonus;
}

/* Select one READY process according to the requested policy. */
static int select_ready(Process processes[], int count,
                       SchedulingPolicy policy)
{
    int best = -1;

    for (int i = 0; i < count; i++) {
        if (processes[i].state != READY)
            continue;

        if (best == -1) {
            best = i;
            continue;
        }

        Process *candidate = &processes[i];
        Process *current_best = &processes[best];

        int choose = 0;

        switch (policy) {
            case SJF_POLICY:
                if (candidate->remaining_time <
                    current_best->remaining_time)
                    choose = 1;
                else if (candidate->remaining_time ==
                         current_best->remaining_time)
                    choose = better_tie(candidate, current_best);
                break;

            case SRTF_POLICY:
                if (candidate->remaining_time <
                    current_best->remaining_time)
                    choose = 1;
                else if (candidate->remaining_time ==
                         current_best->remaining_time)
                    choose = better_tie(candidate, current_best);
                break;

            case PRIORITY_POLICY:
                if (effective_priority(candidate) <
                    effective_priority(current_best))
                    choose = 1;
                else if (effective_priority(candidate) ==
                         effective_priority(current_best))
                    choose = better_tie(candidate, current_best);
                break;

            case RR_POLICY:
            case FCFS_POLICY:
            default:
                choose = better_tie(candidate, current_best);
                break;
        }

        if (choose)
            best = i;
    }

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

static int simulate_internal(Process processes[], int process_count,
                            SchedulingPolicy policy, int quantum,
                            SimulationResult *result)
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

    if (process_count <= 0 || process_count > MAX_PROCESSES)
        return 0;

    if (processes == NULL || result == NULL)
        return 0;

    if (policy < FCFS_POLICY || policy > RR_POLICY)
        return 0;

    if (policy == RR_POLICY && quantum <= 0)
        return 0;

    if (policy != RR_POLICY)
        quantum = RR_QUANTUM;

    memcpy(sim, processes, sizeof(Process) * (size_t)process_count);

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

        /* Admit newly arrived processes. */
        for (int i = 0; i < process_count; i++) {
            if (sim[i].state == NEW && sim[i].arrival_time <= time) {
                change_state(&sim[i], READY, time);
                sim[i].ready_since = time;
                ready_order[i] = order_counter++;
            }
        }

        /* Complete I/O and return processes to the READY queue. */
        for (int i = 0; i < process_count; i++) {
            if (io_pending[i] && io_finish[i] <= time) {
                io_pending[i] = 0;
                change_state(&sim[i], READY, time);
                sim[i].ready_since = time;
                ready_order[i] = order_counter++;
                sim[i].remaining_time =
                    sim[i].bursts[sim[i].current_burst_index];
            }
        }

        /* RR quantum expired: place the running process at queue tail. */
        if (policy == RR_POLICY && current != -1 && rr_used >= quantum) {
            change_state(&sim[current], READY, time);
            sim[current].ready_since = time;
            ready_order[current] = order_counter++;
            current = -1;
            rr_used = 0;
        }

        /* Preemptive policies reconsider the running process each tick. */
        if (policy == SRTF_POLICY || policy == PRIORITY_POLICY) {
            int best_ready = select_ready(sim, process_count, policy);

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
                        effective_priority(&sim[best_ready]) <
                        effective_priority(&sim[current]);
                }

                if (should_preempt) {
                    change_state(&sim[current], READY, time);
                    sim[current].ready_since = time;
                    ready_order[current] = order_counter++;
                    current = best_ready;
                }
            }
        } else if (current == -1) {
            if (policy == RR_POLICY)
                current = select_rr(sim, process_count, ready_order);
            else
                current = select_ready(sim, process_count, policy);
        }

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

        if (last_pid != -1 && last_pid != sim[current].pid)
            context_switches++;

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

        /* CPU burst completed. */
        if (sim[current].remaining_time == 0) {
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
                io_finish[current] = time + io_duration;

                current = -1;
                rr_used = 0;
            }
        }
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
                           policy, quantum, result);
}
