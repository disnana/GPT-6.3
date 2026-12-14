@echo off
setlocal
cd /d "%~dp0"
if not defined GODOT set "GODOT=godot"
if not exist build mkdir build
"%GODOT%" --headless --import || exit /b 1
"%GODOT%" --headless --script tools/notices.gd || exit /b 1
"%GODOT%" --headless --export-release Windows || exit /b 1
if not exist build\Vesper.exe exit /b 1
if not exist build\Vesper.pck exit /b 1
for %%f in (NOTICE.txt README.md Benchmark.cmd) do (
  copy /y "%%f" "build\" >nul || exit /b 1
)
if not exist build\docs mkdir build\docs
copy /y "docs\conductor.jpg" "build\docs\" >nul || exit /b 1
echo Vesper Windows exported to "%CD%\build"
