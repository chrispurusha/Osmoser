# Osmoser on Windows

Experimental since 2026-12-18: it builds for x64 and arm64 and the Mac build is unchanged, but it has not yet been
run against an instrument on Windows.

## Building

On Windows itself, with llvm-mingw in `%USERPROFILE%\Developer\llvm-mingw*` (or `LLVM_MINGW`):

```
powershell -ExecutionPolicy Bypass -File tools\do-windows.ps1 [-Arch arm64|x64] [-Debug] [-Clean]
```

Or cross-built on the Mac with llvm-mingw (`~/Developer/llvm-mingw`, or `$LLVM_MINGW`), as G2Alike and
SynthPatchLibEdit are:

```
tools/do-windows            # x64 and arm64
tools/do-windows arm64      # one (x64 | arm64)
tools/do-windows --debug    # -O1, the log on a console window
tools/do-windows --clean    # GLFW and FreeType again too
```

Result: `build/windows-<arch>/Osmoser.exe`, one self-contained file needing only Windows' own DLLs (OpenGL, winmm
and the C runtime). GLFW and FreeType are built from SynthLib's `ThirdParty` once per architecture and kept.

`./do-release-windows <version>` (run by `./do-release` after the `.dmg`) makes `Osmoser-<version>-windows.zip`:
`Read Me First.txt` and LICENSE at the top, `x64\Osmoser.exe` and `arm64\Osmoser.exe`. It checks that each exe is
a GUI program and carries the version. Unsigned: SmartScreen warns on the first run, and the Read Me says what to do.

## What differs

The sources are `src/` and `../SynthLib/src/` with the files `platform/windows/swaps.txt` names left out, and
`platform/windows/*.c` added. Every other difference is under `#if defined (_WIN32)`, so the Mac compiles exactly
what it did (checked by preprocessing `hakenMidi.c` and `graphics.c` for the Mac before and after: blank lines only).

| | |
|---|---|
| `src/misc.mm` | `miscWin.c`: no native menu bar to make |
| SynthLib's `synthlibMidi.c`, `synthlibMidiPorts.c` | Stubs (G2Alike's): Osmoser's MIDI is its own, in `hakenMidi.c`; SynthLib's MIDI port dialog is linked but never opened |
| `hakenMidi.c` | winmm in place of CoreMIDI: ports by name, an input callback, and a sender thread for the timed output (`hakenMidi.c` notes §17) |
| `graphics.c` | Arial, then Segoe UI, from `C:\Windows\Fonts`; until 2026-12-22 only the Mac's fonts were named and no text was drawn |
| `winCompat.h` | Force-included: POSIX and OpenGL gaps MinGW leaves, and `strsep` |
| `app.rc`, `appIcon.ico` | The exe's and the window's icon, made from the Mac app icon |

## The Osmose's port

Windows does not name the editor ("haken") port: the five ports show as "Osmose 49" and "MIDIIN2..5 (Osmose 49)" /
"MIDIOUT2..5 (Osmose 49)", and the fifth is the one that answers (2026-12-19). Osmoser connects to it by itself;
Instrument > Port lists it as "MIDIOUT5 (Osmose 49)". See `hakenMidi.c` notes §17.

## Not yet known

- Whether winmm, with the sender waking every millisecond, keeps the 0.8 ms pace well enough for a whole template
  to land (the value check and formula check will say).
- Sleep and replug: the port is not reopened by itself.
