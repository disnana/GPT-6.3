#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
logs=$(mktemp -d)
run_test() {
    local name=$1
    shift
    timeout 90 godot --headless "$@" 2>&1 | tee "$logs/$name.log"
    grep -q "STARFALL_${name}PASS" "$logs/$name.log"
    if grep -E 'SCRIPT ERROR|ERROR:' "$logs/$name.log"; then exit 1; fi
}
run_test "" --fixed-fps 30 -- --test
run_test INPUT_ --script tools/check.gd
run_test CAREER_ --script tools/progression.gd
for test in armada commerce contracts linked formation orbit market duel settings audio touch drive radar systems fighter; do
    run_test "${test^^}_" --script "tools/$test.gd"
done
run_test BENCH_ --fixed-fps 30 -- --fleet-benchmark
