@echo off
setlocal
cd /d "%~dp0"
if not defined GODOT set GODOT=godot
if not exist build mkdir build
"%GODOT%" --headless --import || exit /b 1
"%GODOT%" --headless --script tools/notices.gd || exit /b 1
"%GODOT%" --headless --export-release Windows || exit /b 1
for %%f in (NOTICE.txt README.md Benchmark.cmd FleetBenchmark.cmd) do copy /y "%%f" "build\" >nul
