#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
engine="${GODOT:-godot}"
preset="${1:-Linux}"
case "$preset" in
  Windows|Linux) ;;
  *) echo 'Usage: bash tools/build.sh [Linux|Windows]' >&2; exit 2 ;;
esac
mkdir -p build
"$engine" --headless --import
"$engine" --headless --script tools/notices.gd
"$engine" --headless --export-release "$preset"
cp NOTICE.txt README.md build/
mkdir -p build/docs
cp docs/conductor.jpg build/docs/
if [[ "$preset" == Windows ]]; then
  test -s build/Vesper.exe && test -s build/Vesper.pck || exit 1
  cp Benchmark.cmd build/
else
  test -s build/Vesper.x86_64
  chmod +x build/Vesper.x86_64
fi
echo "Vesper $preset exported to $PWD/build"
