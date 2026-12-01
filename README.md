# Osmoser

A native macOS editor and librarian for the Expressive E Osmose and other instruments with Haken Audio's
EaganMatrix sound engine (Continuum, ContinuuMini, EaganMatrix Module). Built on
[SynthLib](https://github.com/chrispurusha/SynthLib). Work in progress: nothing to play with yet.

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
| Application | Osmoser.app: a SUBTRACTIVE tab (two oscillators, mixer, filter) that writes its own layout into the instrument's edit buffer, and a HAKEN tab held for the full editor |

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

## Releases

```
./do-release 0.1.0-beta.1   # the first one: no tag to bump from yet
./do-release beta           # after that: the next beta from the newest V* tag (patch, minor, major, final too)
```

A clean universal (arm64 + x86_64) Release build, ad-hoc signed, in a `.dmg` on the Desktop with a
`Read Me First.txt` on clearing the quarantine flag (the app is not notarized). The script prints the `git tag`
commands; it never tags or pushes.

## Trademarks

Osmose is a trademark of Expressive E. EaganMatrix, Continuum and Haken are trademarks of Haken Audio. This
project is not affiliated with or endorsed by either.

## Working with LLMs

Development uses LLM assistance as a tool for research, coding, debugging and experimentation.
