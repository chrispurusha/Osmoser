# Osmoser - to do

Things to do. ONE LINE PER ITEM - keep it that way. Measurements, reasoning and history go in `findings.md`;
built-but-unchecked work in `to-test.md`.

## Next

- NEXT SESSION (owner, 2026-12-03): switching on Osc 3 or the Delay silences the Osmose until a patch is reloaded - check the block-switch path (subtractive_change_layout, notes §13/§44) against a full template send; likely a bank type change or routing cell lost to a deaf spell, or BANK_PAUSE_MS now 500 (try 2000 first)
- Upload speed (2026-12-03, findings "Upload timing"): 30 s down to 8.1 s (bank pauses 500 ms, one run). Next: replace fixed waits with answers - wait for the instrument's report after the clear; poll with configuration requests after bank changes and mended cells (timeout, three tries, then the fixed wait); try without the 30 ms per layout cell, value check (`OSMOSER_TIMING=1`) as the test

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
- App icon: a new Osmoser icon (owner asked 2026-12-03; still SynthEdit's), and the About box
- Recognise layouts written by older Osmoser versions, or say why a near-match is refused
- If the keepalive does not make the instrument announce preset changes, poll the configuration (or the name) every few seconds

- Subtractive: glide's law (interpolation to time) measured at a few values; a glide that does not slide into a fresh voice's first note
- Subtractive: strike velocity - Z derivative sampled at note start (SG SampleAndHold shape), logarithmic; measured range in findings 2026-12-01
- Subtractive: lateral (X) movement amount on a dial, a pitch bend range from 0 to +-2 semitones; 0 for a classic mono synth where a sideways wobble does not bend the pitch (owner)
- Subtractive: an arpeggiator, if the instrument allows one - none in the EaganMatrix as far as HakenMidi.h shows, so Osmoser would play it over MIDI itself, or say it cannot (owner)

## Later

- HAKEN mode: matrix grid and formula editor; reader for a whole preset (matrix with MatDecHi/Lo, every formula by FormSel, streams, macros, name and ConText)

- Find how the Expressive E side lists and loads the Osmose's own presets (which of the other four ports, which protocol)
- Preset files: save the read structure; send a preset to the engine; read the Haken Editor's .mid archives for their names and ConText
- Matrix and formula view (the full editor), after the analogue panel
- Continuum and EaganMatrix Module: check the probe and reader against them if one is available
- Windows build, as the other SynthLib applications
