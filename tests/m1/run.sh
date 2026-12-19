#!/bin/sh
# Compare the simulator's CSV output against hand-calculated results.
set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT HUP INT TERM
check() {
    name=$1
    expected=$2
    shift 2
    printf 'pid,arrival,completion,turnaround,waiting,response\n%s\n' "$expected" > "$d/expected"
    ./minios sched "$@" --csv > "$d/actual"
    diff -u "$d/expected" "$d/actual"
    echo "PASS $name"
}
printf '1 0 1 5\n2 1 1 3\n3 2 1 1\n' > "$d/worked"
check rr-worked '1,0,9,9,4,0
2,1,8,7,4,1
3,2,5,3,2,2' -a rr -q 2 "$d/worked"
check fcfs-io '1,0,6,6,0,0
2,1,4,3,2,2' -a fcfs tests/sched-io.txt
check sjf-shortest '1,0,16,16,8,8
2,0,3,3,0,0
3,0,8,8,3,3' -a sjf tests/sjf-shortest.txt
check srtf-preempt '1,0,7,7,1,0
2,1,2,1,0,0' -a srtf tests/sched-io.txt
check priority-preempt '1,0,7,7,1,0
2,1,2,1,0,0' -a prio tests/sched-io.txt
printf '3 0 1 1\n1 0 1 5\n2 0 1 3\n' > "$d/unsorted"
check rr-pid-order '1,0,9,9,4,0
2,0,7,7,4,4
3,0,8,8,7,7' -a rr "$d/unsorted"
printf '1 0 1 2\n2 0 1 1\n' > "$d/switch"
check context-switch-cost '1,0,2,2,0,0
2,0,5,5,4,4' -a fcfs -c 2 "$d/switch"
check priority-aging '1,0,17,17,12,12
2,0,25,25,5,0' -a prio --aging 3 tests/priority-aging.txt
./minios sched -a rr -q 2 "$d/worked" > "$d/actual"
grep -F '| P1 0-2 | P2 2-4 | P3 4-5 | P1 5-7 | P2 7-8 | P1 8-9 |' "$d/actual" >/dev/null
grep -F 'Context Switches:        5' "$d/actual" >/dev/null
echo "PASS worked-gantt-and-switches"
if ./minios sched -a rr -q 0 "$d/worked" > /dev/null 2>&1; then
    echo 'FAIL zero quantum'
    exit 1
fi
echo 'PASS invalid-quantum'
