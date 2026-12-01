# Osmoser - design

A living note: what Osmoser is for, what the instrument offers, and the order of work. Measurements and the
history of how something was found go in `findings.md`; the list of what to do is `todo.md`.

## 1. Purpose

A native editor and librarian for EaganMatrix instruments, the Expressive E Osmose first. The Haken Editor (a Max
application) does everything but is slow and awkward to use. Osmoser starts with the part most players want:
**analogue-style subtractive synthesis**, as a fixed panel over a subset of the EaganMatrix, rather than the whole
matrix.

## 2. Sources

Only Haken Audio's published material:

- `HakenMidi.h` - the MIDI protocol, with every controller, stream and poke id named.
- *EaganMatrix Overlay Developer's Guide* (10.52) - how a third-party controller drives a preset: macros, pokes,
  reading names and configuration.
- *EaganMatrix User's Guide* - the engine: matrix, formulas, banks, shape generators, master section.

Names in the code follow `HakenMidi.h` so the two can be read side by side. Nothing from those documents is copied
into the repository.

## 3. The protocol, as Osmoser uses it

- **Ports.** The Osmose shows five MIDI ports; editing is on **"Osmose 49 haken"** (findings 2026-11-23).
  The Haken Editor holds that port, so the two cannot run together.
- **Channel 16** carries configuration: controllers named in `HakenMidi.h`'s `SSL_ch16`; cc56 selects a stream,
  whose data follow two 7-bit bytes per poly pressure message (`AF a b`); cc56 127 ends it. Poke streams
  (19 formula, 20 matrix, 24 kinetic, 25 BiqSin, 26 convolution) carry (id, value) pairs.
- **Channel 1** carries the preset controls: macros i-vi (7-bit, cc12-17) and m7-m90 (14-bit, low bits in cc86 or
  cc97 just before), gains, EQ, recirculator, pedals.
- **Requests** are channel 16 cc109 (Task): 16 current configuration, 32 user preset names, 39 system preset
  names. All read-only.
- **The matrix** arrives as Row (cc40) / Col (cc41) / MatVal (cc44), with MatDecHi/Lo (cc43/42) before a value
  that needs them; formulas follow FormSel (cc34). So a live preset can be read completely in documented form.

## 4. Presets on the Osmose

The EaganMatrix inside the Osmose has 128 user slots of its own; the one playing is in slot 0 and the rest were
empty on the owner's instrument (findings 2026-11-23). The Osmose's own presets are kept on the Expressive E side,
which loads one into the engine when chosen. So:

- Editing works on whatever the Osmose has loaded.
- A librarian for the Osmose's own preset list has to go through the Expressive E side (which port and protocol is
  still to be found), or keep presets as files and send them to the engine.

## 5. Modes

Two rows of tabs: the modes, and under the selected mode its pages (owner 2026-11-23). Layouts are baked into C
tables (no layout files, owner 2026-11-23):

- **SUBTRACTIVE** - OSC, FILTER, GLOBAL: an analogue-style editor over a layout Osmoser writes itself (section 6).
- **HAKEN** - MATRIX, FORMULAS, GLOBAL: the full EaganMatrix editor. Placeholders for now.

More template editors (FM, physical models, ...) can follow as further tabs.

## 6. The subtractive editor

Built from Haken's Overlay model, but Osmoser writes the template itself instead of depending on a preset made in
the Haken Editor: the matrix, the formulas and the bank types can all be written live (findings 2026-11-23).
Osmoser recognises the layout by its matrix, not its name: when the Osmose plays it - fresh, or stored and renamed
- the panel reads its values back and edits it live. When the Osmose plays anything else the page is grey, and the
first touch on a control asks whether to replace the edit buffer with the template (owner, 2026-11-23). Nothing is
stored to flash.

First version, oscillators and filter as the AllAlikes start (code-notes `subtractive.c.md` has the mapping):

| Page | Section | Controls |
|---|---|---|
| OSC | OSC 1 | Wave (saw, square, triangle, LeCaine: a WaveBank), PW, Octave (tracks the whole keyboard), Fine (+-50 c), Stack 1-5 (2 or more switches UNISON on) |
| | OSC 2 | On, Wave, PW, Octave, Semi, Fine, Stack |
| | UNISON | Detune (the further voices, up to about 51 cents) |
| | OSC 3 | On, Type (DSF, INT DSF, PWM), Shape, Octave, Semi, Fine |
| | MIXER | Osc 1, Osc 2, Osc 3, Noise |
| FILTER | FILTER 2 | On, Routing (SERIES / PARALLEL), Type, Slope, Cutoff (offset from filter 1, -3..+3 octaves) |
| FILTER | FILTER | Type (LP, HP, BP, notch, LP/HP shelf, ladder, diode ladder), Slope (6-48 dB; 6 and 18 dB are the 1-pole filters; ladders fixed), Cutoff (20 Hz-10 kHz), Resonance, Env Amt, Mod (vi) depth, Mod To (CUTOFF / ENV AMT: what the mod slider moves) |
| ENV | AMP ENV | Attack, Decay (10 ms-10 s), Sustain, Release (time to -60 dB; the Osmose's knob iv), Curve |
| | FILTER ENV | Attack, Decay, Sustain, Release, Amount (to 10 kHz, added to the cutoff), Curve |
| | KEY DEPTH | Level (how much the key's depth sets the level), Sensitivity (full at 100%..25% depth), Curve (SOFT / LINEAR / HARD) |
| MOD | LFO | Rate (0.1-10 Hz), Shape (SINE / SQUARE), Vibrato and Aftertouch (Y to vibrato; about a semitone at full), Cutoff, PW |
| | CUTOFF MOD | On, Aftertouch (Y), Key Depth (Z squared): each up to two octaves up; Key Track |
| FX | DELAY | On (off by default), Sync (OFF, 1/16 ... 1/2 with triplets and dotted: follows MIDI clock inside the instrument), Time (10 ms-0.8 s), Feedback, Mix |
| | REVERB | On (off by default), Type (SHORT / LONG), Decay, Damping, Darkness, Diffuse, Pre-Delay, HPF, Mix (the recirculator) |
| GLOBAL | PLAY | Mode (POLY / MONO), Mono (LEGATO, RETRIG, RETRIG LIFT), Priority (LAST / LOUDEST), Voices (2-8), Glide |
| | OUTPUT | Pre, Post (the preset's channel 1 controls, raw), Volume (cc7) |

The Osmose's own knobs (macros i-vi) play Cutoff, Resonance, Env Amt, Release, Osc 1 and Mod (the mod slider too), named in the
template's ConText as factory presets do (code-notes `subtractive.c.md` §25). The layout follows the factory
analogue presets (findings 2026-12-01): WaveBank oscillators into one Osc/Filter bank used as the filter.

Envelopes are built from Shape Generators 1-4 and formula persistence (code-notes `subtractive.c.md` §8-11);
LFOs, Z, velocity, drive and effects come next. Limits to
design around as it grows: 44 named formulas and 90 14-bit macros.

The panel follows the AllAlike rules (`../AllAlike/Docs/panel-layout.md`): signal order left to right, units on
dials, two-option controls as flip buttons, double-click to the default.

## 7. Order of work

1. `tools/osmose_probe` - ports, requests, a decoder, raw sends (built).
2. The application: SynthLib window, port choice, the SUBTRACTIVE and HAKEN tabs (built).
3. Subtractive: oscillators, mixer, filter (built, written and read back on the Osmose; to hear).
4. Subtractive: amplifier and filter envelopes (built, measured on the Osmose); next Z and Y, LFO, drive, glide.
5. Reading the layout back into the panel (built); presets of the panel saved as files.
6. HAKEN: the matrix and formula view.
7. Later: the Expressive E side's preset list.

## 8. Optional blocks and the formula budget (owner, built 2026-12-01)

The EaganMatrix has 44 formulas; the full template uses 40. Rather than ever more fixed features, each block beyond
the core (oscillators, filter, envelopes) could be switched on or off - delay, unison detune, LFO routes, key and
touch modulation, velocity - with the template written from the blocks that are on and formulas allocated as they
are, a warning when a block would not fit. Built: blocks OSC 2, OSC 3, UNISON, LFO, CUTOFF MOD, DELAY, FILTER 2; the
layout is described in macro m48; a switch changes only what differs (code-notes subtractive.c.md §44-§50).
