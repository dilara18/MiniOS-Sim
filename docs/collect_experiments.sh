#!/bin/sh
# Run from repository root AFTER writing the three hand predictions.
set -eu
out=${1:-experiment-results}
mkdir -p "$out"
./minios variant 240704017 > "$out/variant.txt"
./minios variant 240704017 --workload > "$out/personal-workload.txt"
./minios variant 240704017 --refs > "$out/personal-refs.txt"
for label in personal cpu-bound io-bound; do
    case "$label" in
        personal) input="$out/personal-workload.txt" ;;
        *) input="tests/experiments/$label.txt" ;;
    esac
    for a in fcfs sjf srtf prio rr lottery; do
        ./minios sched -a "$a" "$input" > "$out/$label-$a.txt"
        ./minios sched -a "$a" --csv "$input" > "$out/$label-$a.csv"
    done
    ./minios sched -a prio --aging 3 "$input" > "$out/$label-prio-aging.txt"
    for q in 1 2 4 8 16; do
        ./minios sched -a rr -q "$q" "$input" > "$out/$label-rr-$q.txt"
    done
done
for label in personal belady; do
    case "$label" in
        personal) input="$out/personal-refs.txt" ;;
        belady) input=tests/final/belady.txt ;;
    esac
    for a in fifo lru opt lfu; do
        for f in 1 2 3 4 5 6 7 8 9 10; do
            ./minios mem page -a "$a" -f "$f" --pages "$input" > "$out/page-$label-$a-$f.txt"
        done
    done
done
for a in first best worst next; do
    ./minios mem alloc -a "$a" -m 60 tests/experiments/alloc.txt > "$out/alloc-$a.txt"
done
for i in 1 2 3 4 5; do
    ./minios sync race -t 8 -n 100000 > "$out/race-mutex-$i.txt"
    ./minios sync race -t 8 -n 100000 --unsafe > "$out/race-unsafe-$i.txt"
done
./minios sync philo -n 5 -m 10 --strategy ordered --seed 1 > "$out/philo-ordered.txt"
./minios sync philo -n 5 -m 10 --strategy waiter --seed 1 > "$out/philo-waiter.txt"
status=0
./minios sync philo -n 5 -m 1 --strategy naive --seed 1 > "$out/philo-naive.txt" || status=$?
test "$status" = 2
./minios sync pc -p 3 -c 2 -b 4 -n 40 --seed 1 > "$out/pc.txt"
./minios sync smokers -n 20 --seed 1 > "$out/smokers.txt"
./minios deadlock bank tests/m2/bank.txt > "$out/bank.txt"
./minios deadlock detect tests/m2/detect.txt > "$out/deadlock.txt"
./minios run tests/final/kernel-check.txt > "$out/kernel.txt"
./minios sched -a srtf "$out/personal-workload.txt" > "$out/prediction-srtf-measurement.txt"
for a in lru lfu; do
    ./minios mem page -a "$a" -f 3 --pages --trace "$out/personal-refs.txt" > "$out/prediction-$a-measurement.txt"
done
printf 'Experiment results saved to %s\n' "$out"
