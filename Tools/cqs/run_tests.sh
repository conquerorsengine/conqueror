#!/bin/bash
# ConquerorScript regression tests: every tests/*.cqs output is compared with tests/*.out. Each test runs in three modes: the interpreter (--nojit), the
# default JIT and the eager JIT (every function / loop is compiled at once).  Usage: run_tests.sh [cqs path]
DIR="$(cd "$(dirname "$0")" && pwd)"
CQS="${1:-$DIR/../../build/bin/cqs}"
pass=0; fail=0
for t in "$DIR"/tests/*.cqs; do
    exp="${t%.cqs}.out"
    [ -f "$exp" ] || continue
    for mode in "--nojit" "" "eager"; do
        if [ "$mode" == "eager" ]; then
            out=$(CQS_JIT_EAGER=1 "$CQS" "$t" --recreate-vm 2>&1 | grep -v '\[CORE\]')
        else
            out=$("$CQS" "$t" $mode --recreate-vm 2>&1 | grep -v '\[CORE\]')
        fi
        if [ "$out" == "$(cat "$exp")" ]; then
            pass=$((pass+1))
        else
            fail=$((fail+1))
            echo "FAIL: $(basename "$t") ${mode:-(jit)}"
            diff <(echo "$out") "$exp" | head -20
        fi
    done
done
echo "passed=$pass failed=$fail"
[ $fail -eq 0 ]
