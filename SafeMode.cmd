@echo off
cd /d "%~dp0"
Godbreak.exe --safe
if errorlevel 1 (
  if exist godbreak.log type godbreak.log
  pause
)
