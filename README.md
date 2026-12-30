# FlipClock

A fullscreen idle clock for Windows, written in C with Win32 and OpenGL. Two split-flap cards show local time in warm white or amber on graphite.

![Both cards flipping from 09:59 to 10:00](docs/flip.gif)

*Renderer preview with Liberation Sans. The Windows app uses Arial.*

## Build and try it

Use Windows 10 or 11 with MinGW-w64 GCC on your PATH. Open PowerShell in the folder containing FlipClock.c and run these commands one at a time.

```powershell
.\build.bat
.\FlipClock.exe --demo
```

Keep the mouse still to watch the seconds flip. Move the mouse to exit the demo. To compile manually, use the following command.

```powershell
gcc -std=c11 -O2 -Wall -Wextra FlipClock.c -o FlipClock.exe -mwindows -lopengl32 -lgdi32 -luser32 -lwinmm -lm
```

## Controls

| PowerShell command | Behaviour |
| --- | --- |
| `.\FlipClock.exe --demo` | Show minutes and seconds immediately |
| `.\FlipClock.exe --preview` | Show hours and minutes immediately |
| `.\FlipClock.exe --test` | Show after five idle seconds, then repeat on each idle period |
| `.\FlipClock.exe` | Run in the background with a five-minute idle delay |
| `.\FlipClock.exe --12h --amber` | Run in the background with AM/PM and amber digits |
| `.\FlipClock.exe --stop` | Exit the running instance |

Combine `--amber` with any display mode. Try `--preview --12h --amber` for a quick look. Demo mode always shows minutes and seconds. Stop the running instance before switching modes or rebuilding.

Mouse or keyboard activity closes previews and hides the clock in background mode. The app leaves keyboard focus in the previous window, so use mouse movement to dismiss it if typing could affect that window.

## How the flip works

1. **update** reads the local clock and retains both faces when a value changes.
2. **glyphs** and **upload** build a texture only for each changed card. The animation reuses those textures.
3. **drawCard** rotates the flap around the centre seam. At the midpoint the old upper half gives way to the new lower half. The shading follows the angle.
4. **render** draws both cards into a back buffer. The app requests vertical sync when available. Elapsed time controls the 585 ms motion, so a missed frame does not extend the flip.

Change `FLIP_MS` or `IDLE_MS` near the top of FlipClock.c and rebuild to adjust timing.

## Scope

The clock runs on the primary display. It does not lock Windows, prevent display sleep or install itself at startup. Set the display timeout longer than the idle delay to see the clock. Actual frame rate depends on the graphics driver and display.
