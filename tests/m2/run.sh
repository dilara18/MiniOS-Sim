#!/bin/sh
# Deterministic M2 cases: compare the output with the .out file.
d=tests/m2
status=0
check() {
    name=$1
    shift
    if ./minios "$@" 2>&1 | diff - "$d/$name.out" >/dev/null; then
        echo "PASS $name"
    else
        echo "FAIL $name"
        status=1
    fi
}
check bank deadlock bank $d/bank.txt
check detect deadlock detect $d/detect.txt
check nodeadlock deadlock detect $d/nodeadlock.txt
check variant variant 240704017
check variant-check variant 220201047 --workload
exit $status
