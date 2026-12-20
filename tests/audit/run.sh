#!/bin/sh
set -eu
d=tests/audit
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT HUP INT TERM
check() {
    name=$1; shift
    if ./minios "$@" > "$temp/out" && diff -u "$d/$name.out" "$temp/out"; then
        echo "PASS audit-$name"
    else
        echo "FAIL audit-$name"; exit 1
    fi
}
./minios sched -a fcfs --trace "$d/trace-order.txt" > "$temp/full"
grep '^t=' "$temp/full" > "$temp/out"
diff -u "$d/trace-order.out" "$temp/out"
echo 'PASS audit-trace-order'
check io-order sched -a fcfs --csv "$d/io-order.txt"
for a in fifo lru opt lfu clock; do
    check single-frame mem page -a "$a" -f 1 --pages "$d/single-frame.txt"
done
check next-inside-free mem alloc -a next -m 20 "$d/next-inside-free.txt"
check bank-prediction deadlock bank "$d/bank-prediction.txt"
./minios sched -a hrn tests/final/lottery.txt > "$temp/full"
grep '^|' "$temp/full" > "$temp/out"
diff -u "$d/hrn.out" "$temp/out"
echo 'PASS bonus-hrn'
check clock mem page -a clock -f 3 --pages tests/final/pages-check.txt
# Check both exit status and the one-line stderr contract.
reject() {
    name=$1; shift
    status=0
    ./minios "$@" > "$temp/out" 2> "$temp/err" || status=$?
    test "$status" = 1
    test "$(wc -l < "$temp/err")" = 1
    echo "PASS invalid-$name"
}
reject frame-count mem page -a fifo -f 0 --pages "$d/single-frame.txt"
reject page-size mem page -a fifo -f 3 -p 0 "$d/single-frame.txt"
reject negative-address mem page -a fifo -f 3 --pages tests/invalid-negative-burst.txt
reject wrong-file sched -a fcfs tests/does-not-exist.txt
reject unknown-variant sched -a mlfq tests/final/lottery.txt
reject unsupported-capstone fs mkfs "$temp/image"
test ! -e "$temp/image"
