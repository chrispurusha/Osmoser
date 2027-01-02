# Osmoser

[![Osmoser: a native editor for the Osmose. For Mac, Windows and Linux](Docs/Osmoser-promo.png)](https://github.com/chrispurusha/Osmoser)

A native editor for the Expressive E Osmose and other instruments with Haken Audio's EaganMatrix sound engine (Continuum, ContinuuMini, EaganMatrix Module).
An application for Mac, Windows (experimental) and Linux (experimental). Work in progress, and tried with an Osmose 49 so far.

**The easiest way to install it is with [ChrisPurushaInstaller](https://github.com/chrispurusha/ChrisPurushaInstaller)**, which also keeps it up to date and can remove it.
Or download it from the [releases page](https://github.com/chrispurusha/Osmoser/releases) and follow the "Read Me First.txt" inside:

| | |
|---|---|
| Mac | `.dmg`: macOS 12 or later, Apple silicon or Intel |
| Windows | `-windows.zip`: Windows 10 or 11. `x64` for an ordinary PC, `arm64` for Windows on ARM |
| Linux | `-linux.tar.gz`: glibc 2.31 or later (Ubuntu 20.04, Debian 11), X11 or XWayland. Intel and ARM |

It is free and open source. Donations are gratefully received: see [Support](#support).

## What it does

Four tabs, each its own way into the sound engine:

| | |
|---|---|
| **SUBTRACTIVE** | An analogue-style synthesizer: oscillators, mixer, filter, envelopes, modulation and effects in the familiar order |
| **FM** | Four operators and eight algorithms |
| **DRUM** | A struck, 16-mode resonator |
| **HAKEN** | The EaganMatrix itself, edited live: connections in words, the matrix, formulas, master effects, convolver, tuning and pedals, MIDI, banks, graphs and presets |

The first three each write their own layout into the instrument's edit buffer, replacing the sound being edited there. The HAKEN tab edits the sound that is loaded.

It is native and quick, with no Max runtime. It talks to the instrument over Haken Audio's published MIDI protocol (`HakenMidi.h` and the *EaganMatrix Overlay
Developer's Guide*).

## Using it

1. Connect the instrument by USB, and close the Haken Editor: it holds the MIDI port Osmoser needs.
2. Open Osmoser. If it says there is no instrument, choose Instrument > **Find Instrument**.
3. Pick a tab, and play.

Rest the pointer on a control to read what it does. Controls > **Tooltips**, or the **?** key, turns this on and off.

## State of it

| | |
|---|---|
| Mac, with an Osmose 49 | What it is made and tried on |
| Other EaganMatrix instruments | They share the protocol, but have not been tried here |
| Windows | Light testing: connecting and reading the preset work, sending a template needs more checking |
| Linux | Not yet tried with a real instrument |
| The HAKEN tab | Every page is built, with Undo and Redo, and sounds can be saved to a file. The newest pages (MASTER to PRESETS) have not yet been tried on an instrument |

The plan is in [Docs/design.md](Docs/design.md), and what is next in [Docs/todo.md](Docs/todo.md). A report helps, that something works as much as that it does not:
please [open an issue](https://github.com/chrispurusha/Osmoser/issues/new) with your instrument, its firmware and your system.

## Building

See [Docs/build.md](Docs/build.md). It is built on a Mac, with [SynthLib](https://github.com/chrispurusha/SynthLib) checked out beside this folder.

## Support

If this is useful to you, you can [buy me a coffee](https://www.buymeacoffee.com/chrispurusha).

## Licence

GPL v3 or later: [LICENSE](LICENSE). Others' work it uses: [THIRD_PARTY.md](THIRD_PARTY.md).

## Trademarks

Osmose is a trademark of Expressive E. EaganMatrix, Continuum and Haken are trademarks of Haken Audio. This
project is not affiliated with or endorsed by either.

## Working with LLMs

Development uses LLM assistance as a tool for research, coding, debugging and experimentation.
