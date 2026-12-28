#!/usr/bin/env bash
# The editor built with AddressSanitizer and UndefinedBehaviorSanitizer (cmake -DCQ_ENABLE_ASAN=ON) on a virtual screen: projects of the Hub's templates are made,
# opened and played. A memory error ends the program at once and is printed with its call stack; undefined behaviour is collected and fails the run at the end.
# usage: sanitizers.sh <bin folder> <output folder> [case ...]
set -uo pipefail
BIN=$(cd "$1" && pwd); mkdir -p "$2"; OUT=$(cd "$2" && pwd); shift 2; ROOT=$(cd "$(dirname "$0")/../../.." && pwd); S=0
CASES=("$@"); [ ${#CASES[@]} = 0 ] && CASES=(linux_smoke template:basic3d template:basic2d template:featuretest template:ar material_preview scene_roundtrip_fps undo_restore_settled)
# Measured on GitHub: 0.6 to 1 s a frame (software OpenGL and the checks together); the time limits of the cases are meant for a graphics card
export CQ_REGRESSION_BIN=$BIN CQ_PROCESS_TIMEOUT=1500 CQ_AUTOMATION_SLOWER=4
# Leaks are not looked for (drivers and GTK keep theirs until the end). The graphics driver makes its programs while running: no protection of those pages
export ASAN_OPTIONS="detect_leaks=0:abort_on_error=0:exitcode=99:log_path=$OUT/asan:allocator_may_return_null=1:detect_odr_violation=0"
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=0:log_path=$OUT/ubsan"
KNOWN=$(python3 "$ROOT/Tools/Tests/regression.py" --list)
RUN=(); for c in "${CASES[@]}"; do grep -qxF -- "${c%@*}" <<< "$KNOWN" && RUN+=("$c") || echo "no such case: $c"; done
[ ${#RUN[@]} -gt 0 ] || exit 2
xvfb-run -a -s "-screen 0 1920x1080x24" python3 -u "$ROOT/Tools/Tests/regression.py" --report "$OUT/cases" "${RUN[@]}" || S=1
if ls "$OUT"/asan.* > /dev/null 2>&1; then
  echo "== AddressSanitizer"; for f in "$OUT"/asan.*; do grep -vE "^=+$" "$f" | head -45; done
  grep -lE "ERROR: AddressSanitizer" "$OUT"/asan.* > /dev/null && S=1
fi
# Every place once, with how often it happened
cat "$OUT"/ubsan.* "$OUT"/asan.* 2>/dev/null | grep -aE "runtime error:" | grep -vE "/External/|/_deps/" | sed -E 's/0x[0-9a-f]+/ADDRESS/g; s/-?[0-9]+\.[0-9e+-]+/NUMBER/g' | sort | uniq -c | sort -rn > "$OUT/undefined.txt"
if [ -s "$OUT/undefined.txt" ]; then echo "== undefined behaviour in our own code: $(wc -l < "$OUT/undefined.txt") places"; head -60 "$OUT/undefined.txt"; S=1; fi
[ $S = 0 ] && echo PASS; exit $S
