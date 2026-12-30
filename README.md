# Osmoser

A native macOS (and, experimentally, Windows and Linux) editor and librarian for the Expressive E Osmose and other instruments with Haken Audio's
EaganMatrix sound engine (Continuum, ContinuuMini, EaganMatrix Module). Built on
[SynthLib](https://github.com/chrispurusha/SynthLib). Work in progress: the SUBTRACTIVE, FM and DRUM tabs are there to play
with, and the HAKEN tab edits the full matrix. Tried only with an Osmose 49 so far.

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, for macOS and Windows. That also keeps it up to date, and can remove it.
Every download, the Linux version included, is on the [releases page](https://github.com/chrispurusha/Osmoser/releases).

## Aims

- **Analogue-style editing first.** A panel of oscillators, filters, envelopes and effects in the familiar order,
  driving a template EaganMatrix preset through its macros and configuration messages - the "overlay" approach
  Haken documents for third-party controllers. The full matrix and formula editor may follow.
- **A librarian.** Read the user and system preset names, select and store presets, keep preset files.
- **Native and quick.** No Max runtime.

It talks to the instrument over Haken Audio's published MIDI protocol (`HakenMidi.h` and the *EaganMatrix Overlay
Developer's Guide*, both from Haken Audio). Close the Haken Editor first: it holds the instrument's USB MIDI port.

## Status

| | |
|---|---|
| `tools/osmose_probe` | Command line: list MIDI ports, watch and decode what the instrument sends, ask for its configuration and preset names. Read-only. Works with an Osmose on firmware 10.52 |
| Application | Osmoser.app: a SUBTRACTIVE tab (two oscillators, mixer, filter), an FM tab (four operators, eight algorithms) and a DRUM tab (a struck 16-mode resonator) that each write their own layout into the instrument's edit buffer, and a HAKEN tab - the full EaganMatrix editor in progress: the matrix and the formula editor work live; global controls, bank properties, graphs and presets are next |

See `Docs/design.md` for the plan and `Docs/todo.md` for what is next.

## Building

Clone beside SynthLib:

```
git clone --recurse-submodules https://github.com/chrispurusha/SynthLib.git
git clone https://github.com/chrispurusha/Osmoser.git
```

`./do-build` builds a universal Release app and installs it in `/Applications` (`--no-install` builds only; it will not
replace a running copy). Or open `Osmoser.xcodeproj` and build; either runs `../SynthLib/do-build` first. The probe needs only the Xcode command
line tools:

```
./tools/do-tools
./build/osmose_probe list
```

After editing source files, run `./do-uncrustify` (`brew install uncrustify`).

**Windows** is cross-built on the Mac with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) in
`~/Developer/llvm-mingw`: `tools/do-windows` builds `build/windows-x86_64/Osmoser.exe` and
`build/windows-aarch64/Osmoser.exe`, each one self-contained file. See [Docs/windows.md](Docs/windows.md).

**Linux** (x86_64 and aarch64) is cross-built on the Mac with zig: `../SynthLib/tools/do-linux-app .` builds
`build-linux-<arch>/Osmoser`. See [SynthLib's build notes](https://github.com/chrispurusha/SynthLib/blob/main/Docs/build.md),
"Linux". Not tried with a real instrument there yet.

## Releases

```
./do-release 0.1.0-beta.1   # the first one: no tag to bump from yet
./do-release beta           # after that: the next beta from the newest V* tag (patch, minor, major, final too)
```

A clean universal (arm64 + x86_64) Release build, ad-hoc signed, in a `.dmg` on the Desktop with a
`Read Me First.txt` on clearing the quarantine flag (the app is not notarized). The script prints the `git tag`
commands; it never tags or pushes. It then runs `./do-release-windows` at the same version, which writes
`Osmoser-<version>-windows.zip` beside the `.dmg` (x64 and arm64; `OSMOSER_RELEASE_SKIP_WINDOWS=1` leaves it out),
and `./do-release-linux`, which writes `Osmoser-<version>-linux.tar.gz` (x86_64 and aarch64, experimental;
`OSMOSER_RELEASE_SKIP_LINUX=1` leaves it out).

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).

## Trademarks

Osmose is a trademark of Expressive E. EaganMatrix, Continuum and Haken are trademarks of Haken Audio. This
project is not affiliated with or endorsed by either.

## Working with LLMs

Development uses LLM assistance as a tool for research, coding, debugging and experimentation.
