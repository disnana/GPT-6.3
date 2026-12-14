@echo off
cd /d "%~dp0"
Starfall.exe --rendering-driver vulkan --resolution 2560x1440 -- --fleet-benchmark
