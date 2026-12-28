# MiniOS-Sim

## Project Overview

MiniOS-Sim is an operating system simulator developed in C11 using POSIX threads.
It implements CPU scheduling, synchronization, deadlock handling, memory
management and the integrated-kernel capstone.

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

Run the automated input, M1, M2, final and audit tests:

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

The input tests print the following summary; the remaining suites print PASS/FAIL per case. The final local run passed 62 cases:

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

## Final submission

Student number: 240704017. Personal variant: lottery, smokers, next fit,
LFU. Capstone option 1: integrated kernel. Bonus choices: HRN scheduling and Clock replacement.

```bash
./minios variant 240704017
./minios variant 240704017 --workload > personal.txt
./minios variant 240704017 --refs
./minios sched -a lottery -q 2 --seed 1 personal.txt
./minios mem alloc -a next -m 40 tests/final/alloc-next.txt
./minios mem page -a lfu -f 3 --pages --trace tests/final/pages-check.txt
./minios mem page -a lru -f 2 -p 16 tests/final/addresses.txt
./minios run tests/final/kernel-check.txt
```

Allocation algorithms: first, best, worst, next.
Page algorithms: fifo, lru, opt, lfu (required), plus clock (bonus).
HRN is also included as an optional scheduler. The file-system capstone
and other variant choices are not selected.

Run all regression tests with `make clean && make test`.
For sanitizer tests, use `make asan` then `make test`. For ThreadSanitizer
safe modes, build with `make tsan`, then run:

```bash
./minios sync race -t 8 -n 100000
./minios sync pc -p 3 -c 2 -b 4 -n 40 --seed 1
./minios sync philo -n 5 -m 10 --strategy ordered --seed 1
./minios sync philo -n 5 -m 10 --strategy waiter --seed 1
./minios sync smokers -n 20 --seed 1
```

Do not use the sanitizer-clean claim for the intentionally unsafe modes.
The naive philosophers case deliberately exits with status 2.

After recording the hand predictions independently, collect the report
measurements from a normal build using `sh docs/collect_experiments.sh`.
The technical report is in [docs/REPORT.pdf](docs/REPORT.pdf). The measured
experiment files and ASan test output are in docs/experiment-results/.
The audit revision passed 62 local test cases. TSan could not start in the
student WSL environment (unexpected memory mapping); a separate Debian Linux
verification of the audit revision completed all five safe modes without
reported TSan warnings. See docs/TSan-verification.txt. Hidden grader tests
were not available. Video is not included under the updated requirements.

AI assistance: ChatGPT helped inspect, edit and test the implementation,
perform worked calculations, analyze real experiment results and prepare
the report. The worked calculations are not claimed to be independent
blind predictions.

Bonus commands:

```bash
./minios sched -a hrn tests/final/lottery.txt
./minios mem page -a clock -f 3 --pages tests/final/pages-check.txt
```

## Integrated Kernel Example

Input: [kernel-simple.txt](tests/final/kernel-simple.txt)

Build and run:

    make clean && make
    ./minios run tests/final/kernel-simple.txt

Expected admission order:

- t=0: P1 is admitted to memory [0-9].
- t=1: P1 requests one resource and it is granted.
- t=2: P1 terminates and releases its memory and resources.
- t=2: P2 is admitted to memory [0-9].
- t=4: P2 terminates.

Expected final memory state:

- Total memory: 10 units
- Used memory: 0 units
- Free memory: 10 units
- Free address range: [0-9]
- Available resources: 1

The final memory state follows from both processes
terminating and releasing their allocations.

Expected output: [kernel-simple.out](tests/final/kernel-simple.out).

To verify the final memory and resource state automatically:

    ./minios run tests/final/kernel-simple.txt --final-state
    make test

The optional flag inspects the actual kernel state after the last process
terminates. It checks that every job has released its memory and resources,
that first fit can allocate the entire memory as one contiguous range, and
that each available resource count equals its original total.

Expected additional output:

    Final memory map: [0-9 FREE]
    Free blocks: 1
    Used memory: 0
    Free memory: 10
    Available resources: 1

The regression suite compares the complete output with
[kernel-simple-state.out](tests/final/kernel-simple-state.out) and also
checks the larger, multi-resource
[kernel-check-state.out](tests/final/kernel-check-state.out) case.
The original run output is unchanged when the flag is omitted.

