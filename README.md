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

Run the five required schedulers:

```bash
./minios sched -a fcfs tests/sched-io.txt
./minios sched -a sjf tests/sjf-shortest.txt
./minios sched -a srtf tests/sched-io.txt
./minios sched -a prio --aging 3 tests/priority-aging.txt
./minios sched -a rr -q 2 tests/rr-quantum.txt
```

The default quantum is 4. Aging is disabled unless `--aging N` is
provided. Context switch cost defaults to 0; use `-c C` to add idle
ticks between different processes.

```bash
./minios sched -a fcfs --trace tests/sched-io.txt
./minios sched -a fcfs -c 2 tests/sched-io.txt
./minios sched -a fcfs --csv tests/sched-io.txt
./minios sched --compare -q 2 tests/sched-io.txt
```

CSV mode prints only the required header and per-process rows, in PID
order. Redirect standard output to a file if needed:

```bash
./minios sched -a fcfs --csv tests/sched-io.txt > results.csv
```

The old positional syntax is still accepted as an alias.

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

Run the automated input, scheduling and M2 tests:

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
Test results: 11/11 passed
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

## Milestone 2

Student number: 240704017, variant v = 25 (lottery, smokers, next, lfu).

    ./minios variant 240704017 [--workload | --refs]
    ./minios sync race -t 8 -n 100000 [--unsafe]
    ./minios sync pc -p 3 -c 3 -b 5 -n 100 [--seed S]
    ./minios sync philo -n 5 -m 100 --strategy naive|ordered|waiter [--seed S]
    ./minios sync smokers -n 20 [--seed S]
    ./minios deadlock bank tests/m2/bank.txt
    ./minios deadlock detect tests/m2/detect.txt

Checks: `make test`, `make asan`, `make tsan`.
## M2 Expected Results

### Race Condition (Mutex Mode)

```bash
./minios sync race -t 8 -n 100000
```

Expected and actual counter: 800000
(8 threads x 100000 increments).
The mutex protects the shared counter.

### Deadlock Detection and Recovery

```bash
./minios deadlock detect tests/m2/detect.txt
```

Expected result: T1, T2, T3 and T4 are
detected as deadlocked.
T4 is terminated, allowing the remaining
threads to finish.
The final output is `NO DEADLOCK`.

Both examples were tested successfully.
