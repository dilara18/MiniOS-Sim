#!/bin/sh
# Check the assignment examples and deterministic regression cases.
set -eu
d=tests/final
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT HUP INT TERM
check() {
    name=$1; shift
    if ./minios "$@" > "$temp/out" && diff -u "$d/$name.out" "$temp/out"; then
        echo "PASS $name"
    else
        echo "FAIL $name"; exit 1
    fi
}

check prefixed sched -a rr -q 2 --csv "$d/prefixed.txt"
./minios sched -a lottery -q 2 --seed 1 "$d/lottery.txt" > "$temp/full"
grep '^|' "$temp/full" > "$temp/out"
diff -u "$d/lottery.out" "$temp/out"
echo 'PASS lottery'
for a in fifo lru opt lfu; do
    ./minios mem page -a "$a" -f 3 --pages "$d/pages-check.txt" > "$temp/full"
    printf '%s %s\n' "$a" "$(awk '/^Page faults:/ {print $3}' "$temp/full")"
done > "$temp/out"
diff -u "$d/pages-check.out" "$temp/out"
echo 'PASS pages-check (FIFO LRU OPT LFU)'
for f in 3 4; do
    ./minios mem page -a fifo -f "$f" --pages "$d/belady.txt" > "$temp/full"
    printf '%s %s\n' "$f" "$(awk '/^Page faults:/ {print $3}' "$temp/full")"
done > "$temp/out"
diff -u "$d/belady.out" "$temp/out"
echo 'PASS Belady anomaly'
check addresses mem page -a lru -f 2 -p 16 "$d/addresses.txt"
for a in first best worst; do
    check alloc-merge mem alloc -a "$a" -m 64 "$d/alloc-merge.txt"
done
check alloc-next mem alloc -a next -m 40 "$d/alloc-next.txt"
check kernel-check run "$d/kernel-check.txt"
check kernel-simple run "$d/kernel-simple.txt"
check kernel-simple-state run "$d/kernel-simple.txt" --final-state
check kernel-check-state run "$d/kernel-check.txt" --final-state
./minios sync pc -p 3 -c 2 -b 2 -n 40 --seed 3 > "$temp/out"
grep -x 'consumed: 40/40 checksum: 820' "$temp/out" >/dev/null
grep -x VERIFIED "$temp/out" >/dev/null
echo 'PASS producer-consumer'
./minios sync smokers -n 20 --seed 1 > "$temp/out"
grep -x 'cigarettes: 20' "$temp/out" >/dev/null
grep -x VERIFIED "$temp/out" >/dev/null
echo 'PASS smokers'
for strategy in ordered waiter; do
    ./minios sync philo -n 5 -m 10 --strategy "$strategy" --seed 1 > "$temp/out"
    test "$(grep -c 'meals=10 ' "$temp/out")" = 5
    echo "PASS philosophers-$strategy"
done
status=0
./minios sync philo -n 5 -m 1 --strategy naive --seed 1 > "$temp/out" || status=$?
test "$status" = 2
grep -x 'DEADLOCK suspected' "$temp/out" >/dev/null
echo 'PASS philosophers-naive'
check bank-extra deadlock bank "$d/bank-extra.txt"
./minios sync race -t 8 -n 100000 > "$temp/out"
grep -x 'expected: 800000' "$temp/out" >/dev/null
grep -x 'actual: 800000' "$temp/out" >/dev/null
echo 'PASS race-mutex'
for a in first best worst next; do
    ./minios mem alloc -a "$a" -m 60 "$d/alloc-fits.txt" > "$temp/full"
    printf '%s %s\n' "$a" "$(grep '^\[' "$temp/full" | tail -1)"
done > "$temp/out"
diff -u "$d/alloc-fits.out" "$temp/out"
echo 'PASS allocator-policy-differences'
