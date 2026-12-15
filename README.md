# MiniOS-Sim

## Project Overview

MiniOS-Sim is a CPU scheduling simulation project developed in C.
It simulates different CPU scheduling algorithms and compares their
performance using process execution metrics.

## Supported Scheduling Algorithms

- First Come First Served (FCFS)
- Shortest Job First (SJF)
- Shortest Remaining Time First (SRTF)
- Priority Scheduling
- Round Robin (RR)

## Requirements

- GCC compiler
- GNU Make
- Linux operating system
- C11 compatible compiler

## Compilation

Clone the repository and enter the project directory:

```bash
git clone https://github.com/dilara18/MiniOS-Sim.git
cd MiniOS-Sim
```

Compile the project:

```bash
make
```

## Running the Program

Run a single scheduling algorithm:

```bash
./minios tests/sched-io.txt FCFS
```

Other supported algorithms:

```bash
./minios tests/sched-io.txt SJF
./minios tests/sched-io.txt SRTF
./minios tests/sched-io.txt PRIORITY
./minios tests/sched-io.txt RR
```

Enable execution trace:

```bash
./minios tests/sched-io.txt FCFS --trace
```

Export simulation results to CSV:

```bash
./minios tests/sched-io.txt FCFS --csv
```

Compare all scheduling algorithms:

```bash
./minios tests/sched-io.txt --compare
```

Export comparison results:

```bash
./minios tests/sched-io.txt --compare --csv
```

## Workload File Format

Each process is represented using the following format:

```text
PID ARRIVAL PRIORITY CPU IO CPU ...
```

Example:

```text
1 0 2 3 2 1
2 1 1 1
```

The workload parser validates process IDs, arrival times, priorities,
CPU/I/O burst sequences and input values.

Empty lines and lines starting with `#` are ignored.

## Testing

Run the automated input validation tests:

```bash
make test
```

The test suite checks:

- Valid workload input
- Minimum valid workload input
- Negative burst values
- Duplicate process IDs
- Empty workload files
- Invalid numeric values
- Negative arrival times
- Maximum process count
- Maximum valid burst count (31)
- Invalid even burst count (32)

Expected successful test summary:

```text
Test results: 10/10 passed
```

## Expected Output

A successful simulation displays:

- Gantt Chart
- Process Metrics
- Completion Time
- Turnaround Time
- Waiting Time
- Response Time
- Average Turnaround Time
- Average Waiting Time
- Average Response Time
- CPU Utilization
- Throughput
- Context Switches

Comparison mode displays the performance metrics of all supported
scheduling algorithms.

## Cleaning Build Files

Remove generated executables:

```bash
make clean
```
