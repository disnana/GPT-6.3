#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
godot --headless --import
godot --headless --script tools/notices.gd
godot --headless --export-release "${1:-Linux}"
cp README.md NOTICE.txt Benchmark.cmd FleetBenchmark.cmd build/
