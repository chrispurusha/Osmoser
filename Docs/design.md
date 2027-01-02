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

- **HAKEN** - MATRIX, FORMULAS, GLOBAL: the full EaganMatrix editor (section 9). First, and the mode Osmoser opens
  on (owner, 2026-12-18).
- **SUBTRACTIVE** - OSC, FILTER, GLOBAL: an analogue-style editor over a layout Osmoser writes itself (section 6).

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
6. HAKEN: the full EaganMatrix editor, in the stages of section 9.
7. Later: the Expressive E side's preset list.

## 8. Optional blocks and the formula budget (owner, built 2026-12-01)

The EaganMatrix has 44 formulas; the full template uses 40. Rather than ever more fixed features, each block beyond
the core (oscillators, filter, envelopes) could be switched on or off - delay, unison detune, LFO routes, key and
touch modulation, velocity - with the template written from the blocks that are on and formulas allocated as they
are, a warning when a block would not fit. Built: blocks OSC 2, OSC 3, UNISON, LFO, CUTOFF MOD, DELAY, FILTER 2; the
layout is described in macro m48; a switch changes only what differs (code-notes subtractive.c.md §44-§50).

## 9. The full EaganMatrix editor (HAKEN mode)

Owner, 2026-12-18: reproduce the Haken Editor natively, all of it - the Max application is slow and a Max update can
break it. Everything below is from the User's Guide (chapters 1.4, 2, 6-8) and `HakenMidi.h`; the screen layout is
Osmoser's own, not a copy of the Max patch.

### 9.1 What the Haken Editor does

| Area | What it shows and edits | Protocol |
|---|---|---|
| Matrix | 17 source rows x 61 destination columns; each cell a formula A..V / A'..V', W X Y Z, a constant 1-9 or .0001-.9999, x^2 / x^3, or empty; a cell can be muted | ccRow, ccCol, ccMatDecHi/Lo, ccMatVal (+64 muted), MatOp 121-123 |
| Column headings | Osc/Filter 1-5 type and option (DSF, PWM, Jenny, phase, noise, LP ... ladder, tanh, crush, grain), Extreme; Banks A/B/C type and their column modes; SG 1-5 type; row types of the Audio and Sub rows | s_Mat_Poke 72-107 |
| Formula list | A..V, A'..V': which exist, which are in the matrix, select one to edit | ccFormSel, s_Thumbnail |
| Formula editor | operator; W (constant, gated, SG 1-5/1b-5b and shape, FDelay tap, RMS; height, multiplier, scaler, note zone); X, Y, Z (each: begin/end shelves, transfer curve, initial/continuous/derivative/relative, multiplier, macro); ancillary 1 and 2 (op, value, domain, lookup, nn, limit); interpolation, persistence, reluctance; blend and the secondary values; copy primary to secondary | s_Form_Poke, ccFormCopy |
| Bank properties | BiqBank / SineBank (sF, qF, B, R, C, sB, qBsP, sA, spectral peaks, column selects) and Kinetic (A K M G H V E P S Q, nonlinearities, trim) | s_BiqSin(_Poke), s_Kinet(_Poke) |
| Graphs | the main graph and two offset graphs (48 points, 0..96), the pitch-trim points, the 48-note pattern | s_Graph..GraphO2(_Poke), s_GraphT0/T1 |
| C1 panel | macros i-vi, pedals (sustain, sos, sos2, jacks and their ranges), audio in, polyphony and priority, mono, octave, rounding and tuning | ch1 cc, s_Mat_Poke 6, 10, 39, 46, 48, 52-54 |
| C2 panel | Pre, Post, compressor / master tanh, recirculator type, six dials and mix, convolution (four IRs: data, length, shift, width, attenuation; index and mix), tilt EQ | ch1 cc 18-26, 83-96, s_Mat_Poke 3, 4, 15, 16, 62, s_Conv(_Poke) |
| C3 panel | CVC, MPE MIDI I/O (bend range, Y and Z encoding, note mode), routing, playing-surface direction, split and touch area | s_Mat_Poke 1, 2, 35, 36, 40-45, 60, 63 |
| Presets | 128 user slots in banks of 16; system presets by category with a text search; load, store, rename; preset text (ConText: macro names, category tags, author) | ccBankH/BankL/program change, ccStore, Task 32/39, s_Name, s_ConText |
| Files | save and load preset files (.mid archives) | ccDInfo archive create and retrieve |
| Monitoring | a formula's or column's live value | MatOp 106/108 + s_Float |
| 14-bit macros | test offsets for m7..m90 | ch1 cc + cc86/97 |

### 9.2 Widgets it needs that Osmoser does not have

The panel offers dials, flip buttons and lists, and SynthLib a breakpoint graph, envelopes, menus, alerts and a file
browser. Also needed:

1. **Matrix grid** - cells with formula letters or constants, row and column headings grouped by section, a selected
   cell with crosshairs, a hover readout naming the row and column, keyboard entry (letters, digits, a decimal,
   arrows, Delete, Space to mute, Escape), drag a cell's value to another cell.
2. **Formula strip** - one formula as W, X, Y, Z boxes joined by its operator, then ancillary, interpolation,
   persistence and blend; each box a small picture of its transfer (shelves and curve) whose four points drag.
3. **Shelf graph** - the X/Y/Z box: left shelf height (VBeg), right shelf height (VEnd), and where each shelf ends
   (HBeg, HEnd, 0..12), drawn through the transfer curve; drag the corners. Not a breakpoint graph: the points are
   tied in pairs.
4. **Value chip** - a small text value (a multiplier, a macro name, an ancillary value) that opens a list or drags,
   for the many choices too small for a dial.
5. **Text field** - preset name, macro names in ConText, search. G2Alike has one (`textEdit.c`) tied to its patch;
   a general one belongs in SynthLib.
6. **48-point graph** - drawn by dragging across it (main and offset graphs, the note pattern).
7. **Preset list** - 128 slots in banks of 16; category filters and search for the system presets.
8. **Keyboard focus** - which widget owns the keys; today Osmoser takes only Cmd-Q.

Widgets 3, 5 and 6 are SynthLib candidates (every editor wants a text field); they start in Osmoser and move once a
second user appears.

### 9.3 Order of work

1. The reader: matrix constants (MatDecHi/Lo), mutes, ConText, graphs, Kinetic, BiqSin and Conv streams; every
   formula the matrix uses read on entering HAKEN mode.
2. MATRIX: the grid with headings from the bank and osc/filter types, selection and keyboard entry, live writes;
   heading clicks set the types.
3. FORMULAS: the list and the formula strip, every s_Form_Poke id editable.
4. GLOBAL: the C1/C2/C3 controls on the existing panel widgets.
5. Bank properties and graphs.
6. Presets: user slots, system presets, store, rename, ConText.
7. Preset files and the live value monitor.

### 9.4 Comms, for both modes (owner, 2026-12-18)

The HAKEN pages use the same send and read-back layer as the subtractive editor, so improving it helps both.
Measured (findings 2026-12-18): the instrument answers a formula request every ~57 ms whatever is queued, a formula
the matrix does not use is a fresh one, and a used one differs from fresh in ~9 of its 79 ids.

Done:

- HAKEN edits are shown at once and not followed by a configuration request; a drag sends FormSel once, not per
  step (each FormSel draws a whole formula back); the formula is read once, 0.3 s after the last edit.
- Formula reads: two requests out at once, and only the formulas the matrix uses - 1.3 s instead of 4.4 s.

Next, in order of payoff:

1. **Formulas as differences.** Tested 2026-12-18: clearing the matrix keeps the formulas, so a fresh template
   still sends them whole. A block switch on our verified layout now sends only the ids that changed (790 -> 636
   ids on the test switch; the rest are formulas new to the layout).
2. **Answers instead of fixed waits** after uploads and bank changes (todo "Upload speed").
3. **MatOp 124 (matRefresh: matrix, current formula, text)** may be a lighter re-read than Task 16 after a HAKEN
   edit that changes structure - to measure.
4. The random silence after uploads (todo, first item) - not speed, but in the same layer.

### 9.5 Making the matrix easier (owner, 2026-12-30)

The grid stays as it is. Beside it:

- CONNECTIONS, a page of its own: what goes into each part of the sound and where it goes, in words, with menus in place
  of codes (code-notes/connections.c.md).
- What a formula comes to, in words, on every page; ready-made formulas; a copy of a shared one.
- On MATRIX: only the rows and columns in use, buttons for every key, copy and paste, cells of one formula lit together.
- Undo and redo.

## 10. More template editors

The subtractive editor's way - a template Osmoser writes, a panel on its macros and pokes - fits other engines in the
EaganMatrix (User's Guide chapter 6). Candidates, cheapest first; each must fit 44 formulas and 90 macros:

| Editor | Built from | Panel |
|---|---|---|
| FM | 2-4 DSF oscillators, each into the next one's F column (Guide tutorial 1) | ratio, index and envelope per operator, feedback, algorithm |
| Drum | a resonant drum voice (Guide tutorial 2) per key range | pitch, sweep, decay, noise, tone |
| Modal / struck | BiqBank resonators excited by a noise burst or a Kinetic model | partial spread, damping, inharmonicity, brightness, strike |
| Plucked and blown | MicroDelay waveguides | pluck position, damping, feedback, breath noise |
| Organ / additive | SineBank partials as drawbars, or the Additive bank's analyses | drawbars, percussion, click, analysis choice |
| Vocal | BiqMouth formants | vowel morph across the keys or on Y |
| Granular / spectral | SineSpray, HarMan over the built-in spectral sets | grain size, density, scatter, set morph |

FM first: it reuses the oscillator, envelope and macro machinery the subtractive editor already has.

**FM, built 2026-12-18.** An FM tab after SUBTRACTIVE: four DSF operators in banks 1-4, phase-modulating one
another through their In columns, eight algorithms, operator 4 feeding back into itself, an amplifier envelope and
one mod envelope shared by the modulators. Per operator Ratio (0.5, 1-14), Fine, Level and Bright (the DSF's own
partials); Index on knob i, Feedback ii, Env Amount iii, Release iv, Op 2 level v, Mod vi. 30 formulas whatever the
algorithm; an algorithm change is a layout change (four formulas and the cells). See `code-notes/fm.c.md`.

**Drum, built 2026-12-18.** A DRUM tab after FM: a 16-mode BiqBank struck by a burst of filtered noise, the same
noise also mixed in as a layer, and a pitch sweep at the strike. Tune, Spread, Inharm, Decay (20 ms to 8 s, the law
measured), Tone, Ring and Level for the body; Strike, Length and Tone for the excitation; Sweep amount and time;
Noise level and decay. Decay on knob i, Tone ii, Sweep iii, Spread iv, Noise v, Strike vi. One layout, 18 formulas.
See `code-notes/drum.c.md`.

Every template editor is a `tTemplate` (`template.h`) that `graphics.c` sends, recognises and checks the same way,
and builds from the shared parts in `templateParts.c` (`code-notes/graphics.c.md` §22). A new one is a file like
`fm.c`, a mode, and a row in `kTemplates[]`.

### 9.6 Built (2027-01-01)

The pages, in order: CONNECTIONS, MATRIX, FORMULAS, MASTER, CONVOLVER, PLAYING, MIDI, BANKS, GRAPHS, PRESETS. All share one
view of the sound, one way to change it and one undo (`hakenShared.h`, `hakenEditor.c` notes §14). A sound can also be saved
to a file of Osmoser's own. What is left is in `todo.md`, and what needs the instrument in `to-test.md`.
