@echo off
cd /d "%~dp0"
gcc -std=c11 -O2 -Wall -Wextra FlipClock.c -o FlipClock.exe -mwindows -lopengl32 -lgdi32 -luser32 -lwinmm -lm
if errorlevel 1 (
  echo Build failed. Check that MinGW-w64 GCC is on PATH and FlipClock is stopped.
  pause
  exit /b 1
)
echo Built FlipClock.exe. Run FlipClock.exe --demo to preview.
