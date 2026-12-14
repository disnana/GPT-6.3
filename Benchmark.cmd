@echo off
cd /d "%~dp0"
Vesper.exe --rendering-driver vulkan --resolution 2560x1440 -- --benchmark
