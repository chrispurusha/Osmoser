# Osmoser - to do

Things to do. ONE LINE PER ITEM - keep it that way. Measurements, reasoning and history go in `findings.md`;
built-but-unchecked work in `to-test.md`.

## Next

- The Osmose goes silent at random after uploads and block switches (owner 12-03; reproduced 12-07): twice in nine tries, once after an Osc 3 switch followed by a full upload, once when a full upload landed on a switch still in progress. Clean switches (Osc 3 off/on, Delay on), full uploads with or without Osc 3, and an upload over our own layout all sounded. Once silent it stays silent through full uploads and a MIDI program change; a patch change on the panel restores it - so the lost state is one a preset carries and the template does not set. Third time (12-07): a plain full upload without Osc 3 over our Osc 3 layout. Its configuration dump (config_silent.txt beside config_sounding.txt, /Volumes/ext-ssd/Captures/Osmoser/blockswitch/) matches the sounding one outside the layout - so what is lost is not in the configuration reply; look at the Osmose's own side (what a panel patch change resets and a haken upload does not). A program change on the haken or play port (12-07) neither changed the patch nor brought the sound back; only the panel does. Since 12-07 the panel greys while a send is in flight (graphics notes §18), which closes the switch-on-a-switch route
- Upload speed (2026-12-03, findings "Upload timing"): 30 s down to 8.1 s (bank pauses 500 ms, one run); 6.6 s since 12-18 (0.8 ms pace, no clear pause). Next: replace fixed waits with answers - wait for the instrument's report after the clear; poll with configuration requests after bank changes and mended cells (timeout, three tries, then the fixed wait); try without the 30 ms per layout cell, value check (`OSMOSER_TIMING=1`) as the test

- Subtractive: Z (pressure) and velocity on the amp envelope; key tracking on the cutoff; a negative filter envelope amount
- Subtractive: envelope curves (SG gentle/steep shapes) and attacks under 10 ms (W x1000 or a second multiplier)
- Subtractive: the phase generator (7 SAWS) sounded nearly a sine, yet HakenMidi.h says OscFilOpt 0 IS sum of seven - find out why
- Subtractive: PWM oscillator as a third wave choice (OscFilTyp 18, in a free Osc/Filter bank, OscFilOpt 0 linear / 1 exponential; width on the B column), per HakenMidi.h
- Subtractive: Y to resonance or pulse width as further MOD choices
- Subtractive: extra LFOs (owner) - all 5 SGs are used (4 envelope, 1 LFO); SG5 as dualSG (idSgTyp 3) gives a second, 5b; each LFO's routes need formulas, so as a block that trades against others
- Subtractive: stereo delay (taps T1/T2 on the Audio rows, RowTyp1 1) and a chorus (VDelay is per voice); the recirculator as reverb with a type choice
- Subtractive: if MIDI clock cannot reach the formulas, Osmoser follows clock itself and writes the delay time (works only while it runs)
- Subtractive: read a few analogue factory presets back from the instrument (play the archive into the edit buffer, Task 16 + every FormSel) to get their types and formulas in documented form
- Subtractive: OSC fine tune (X Trim, .05 cent steps)
- Subtractive: the previous preset's convolution settings when sending the template (AudIn, RoundRate, EQ mix and compressor mix are now put to neutral)
- Subtractive: release on a knob via Blend into a secondary persistence (Overlay Guide's filter-cutoff example)
- Subtractive: scale WaveBank level by voice count, so Voices does not change loudness
- Save and load the panel as a file
- Instrument menu: show "no port" and "Haken Editor holds the port" clearly; reconnect after sleep and replug
- About box (the icon is SynthPatchLibEdit's new one since 2026-12-12, as the owner asked)
- Recognise layouts written by older Osmoser versions, or say why a near-match is refused
- If the keepalive does not make the instrument announce preset changes, poll the configuration (or the name) every few seconds

- Subtractive: glide's law (interpolation to time) measured at a few values; a glide that does not slide into a fresh voice's first note
- Subtractive: strike velocity - Z derivative sampled at note start (SG SampleAndHold shape), logarithmic; measured range in findings 2026-12-01
- Subtractive: lateral (X) movement amount on a dial, a pitch bend range from 0 to +-2 semitones; 0 for a classic mono synth where a sideways wobble does not bend the pitch (owner) - not reachable over the Haken port: the range is the Osmose's own Sensitivity > Bending (findings 2026-12-08); a Haken-side Off is X Quant 1 on the pitch formula, which holds only while Bending is 1/2 st or less
- Subtractive: an arpeggiator, if the instrument allows one - none in the EaganMatrix as far as HakenMidi.h shows, so Osmoser would play it over MIDI itself, or say it cannot (owner)

## HAKEN mode (design §9)

- GLOBAL page: C1 (macros i-vi, pedals and ranges, audio in, polyphony, priority, mono, octave, rounding, tuning) on the panel's dials and lists
- GLOBAL page: C2 (Pre, Post, compressor / master tanh, recirculator type, dials and mix, convolution, tilt EQ) and C3 (CVC, MPE I/O, routing, split, touch area)
- MATRIX: column names per bank type (BiqBank sF qF ..., WaveBank, delays' In D T1-T4 Hold) and per Osc/Filter type, from the User's Guide chapter 6
- MATRIX: bank column modes (ColModeA1/A2, B1/B2), BankParam (WaveBank wave, biq deflate), BqExt, SSet, TimeSel, AliasDelay in the heading menus
- MATRIX: drag a cell's value onto another cell (the Guide's matBegPos / matSelPos), and copy / paste a cell
- MATRIX: the formula list greys only formulas that do not exist - the Thumbnail stream seems to list all 44, so check what it says for an unused one
- FORMULAS: the blend shelf (HBegBl/HEndBl with TransBl) as a fourth graph; X's Quantize - check whether QuantX is an index into the Quant list or the value
- FORMULAS: the shelf curves drawn from the instrument's own laws (watch a formula with MatOp 108 across a sweep) rather than an impression
- Bank properties pages: BiqBank / SineBank and Kinetic (s_BiqSin_Poke, s_Kinet_Poke), as the Guide's property panels
- Graphs: main and two offset graphs, 48 points each, drawn by dragging; the pitch-trim points; the 48-note pattern
- Presets: user slots in banks of 16, system presets by category with search, load, store, rename; ConText (macro names, categories, author)
- A text field widget (preset name, macro names, search) - start from G2Alike's textEdit.c, then SynthLib
- Live value monitor: a formula's or a column's value (MatOp 106/108, s_Float) beside the formula
- Undo for HAKEN edits (cell, Mat_Poke and formula pokes are each one old value)
- Preset list: collect the Name streams between Task 54 and 55 (one per user slot) - the reader now ignores them (hakenMidi notes §16)

## Comms (both modes, design §9.4)

- Full template upload: formulas go whole (clear keeps formulas); differences only if the formulas were read since the last preset load - probably not worth it
- Answers instead of fixed waits after uploads (see "Upload speed" above)
- Subtractive block switches take about 10 s: they sit out the whole 5 s settle after the routing cells; ask for the configuration sooner and retry (findings 2026-12-18)
- Measure MatOp 124 (matRefresh) as a lighter re-read than Task 16
- The random silence after uploads (first item above)

## More template editors (design §10)

- FM (built 12-18, not yet heard): voice, sounds and laws by ear (`to-test.md`), then a per-operator envelope if the shared mod envelope is too little
- FM: an algorithm diagram on the OPERATORS page (the list names them in text)
- FM: feedback on another operator than 4, and a Bright law heard against S
- Then drum, modal, waveguide, organ, vocal, granular - one tab each

## Later


- Find how the Expressive E side lists and loads the Osmose's own presets (which of the other four ports, which protocol)
- Preset files: save the read structure; send a preset to the engine; read the Haken Editor's .mid archives for their names and ConText
- Matrix and formula view (the full editor), after the analogue panel
- Continuum and EaganMatrix Module: check the probe and reader against them if one is available
- Undo and redo (owner 2026-12-14: every app and plug-in needs them): edits sent to the Osmose, preset moves and renames, through SynthLib's shared stack when built (SynthLib `TODO.md`); G2Alike's `undo.c` is the model
