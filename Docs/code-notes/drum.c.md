# drum.c - notes

The longer comments for `src/drum.c` and `src/drum.h`, numbered; the code refers here as `// notes §k`.

## 1. The layout

A modal drum, after the User's Guide's tutorial 2 (resonant drum) but built here from the Guide's tables, not from
the tutorial's preset. Bank A is a BiqBank of 16 modes (`BankA` BiqBank, `BqExtA` 1, column modes 0, deflation 1):
16 biquad band-pass filters whose first mode is at the F column's frequency. Osc/Filter bank 1 is a low-pass filter
(`OscFilTyp` 5) on the Noise row; its output is the strike, into the BiqBank's excitation column, and is also mixed
straight into SL and SR as the noise layer (snare wires, breath). The BiqBank's row goes to SL and SR through the
Level formula. The recirculator is off, the mod slider drives vi (the Strike), and the audio input, rounding, EQ and
compressor mixes are zeroed as in the subtractive template (`subtractive.c.md` §60).

18 formulas, fixed roles A onwards, one layout. A bank type changes in the structural pokes, so the send pauses
`BANK_PAUSE_MS` after them (`fm.c.md` §7 for the order of a send).

The drum rings on after the key is let go, as a struck drum does; there is no amplifier envelope on the body. All
Sound Off does not stop a ringing BiqBank voice (2026-12-18): only its own decay does, which is one reason the
Decay dial stops at 8 s (§5).

## 2. Recognising it

Macro m48 holds the word 0x1800 over 0x2000 (the subtractive editor's words are 1-256, FM's 0x1000-0x17FF). With
the word, every cell must be in place and the bank, filter and SG types and the BiqBank's column selections as
written; anything else is "not the drum layout".

## 3. Knobs

i Decay, ii Tone, iii Sweep, iv Spread, v Noise, vi Strike (and the mod slider); the rest on m7 onwards. The knob
names go into the ConText as factory presets write them (`subtractive.c.md` §25).

## 4. Pitch

`tp_pitch_formula()` (`templateParts.c.md` §2) with the sweep formula as its first ancillary: F = key x (1 + 3 x
Sweep x E) x Tune / 16, E the sweep envelope falling from 1 to 0. Tune is a ratio on m7 over a span of 16, as FM's
ratios, -36 to +36 semitones; its default -12 puts middle C's first mode at 262 Hz (the Osmose's own C for key 60
is 523 Hz). Sweep up to +24 semitones at the strike, measured: at full amount the first 15 ms sit about two octaves
up and fall to the key's pitch within the sweep time.

## 5. Decay

The B column (bandwidth, added to the BW property, which is written 0) sets how long the modes ring. Measured at
262 Hz (2026-12-18, `/Volumes/ext-ssd/Captures/Osmoser/drum/b4_*`), the T60 falls by a decade for every 0.2 of B:

| B | 0.4 | 0.5 | 0.6 | 0.8 | 1.0 |
|---|---|---|---|---|---|
| T60 | about 7 s | 2.7 s | 0.86 s | about 0.07 s | about 0.015 s |

T60 = 2.7 s x 10^(-5 (B - 0.5)). Below 0.4 a mode rings for tens of seconds, so the dial runs from 20 ms to 8 s
(B 0.93 to 0.40) on that law and its text is the time at middle C. Higher notes decay faster (T60 0.47 s an octave
up, 1.16 s an octave down at the same B), as the bandwidths scale with the mode frequencies.

## 6. The BiqBank's columns

A BiqBank has six selectable columns after ▲ and F; each adds to the property of the same name (Guide 6.3). They are
written in the BiqSin poke stream (25) as Sel3..Sel8 = sF, qF, B, sA, sB, none, and every property is written 0
(R, the even/odd ratio, at its neutral 50 - its -1..1 range is 0..100 there), so the columns alone set the sound.
Measured 2026-12-18 at 262 Hz:

- **sF (Spread)**, mode n at F x (1 + sF (n - 1)): 1 harmonic (262, 524, 785 Hz), 1.5 gives 655 Hz for mode 2, 0.6
  gives 419 Hz. The dial runs 0.25 to 2; 0.6 is the default, near a membrane's first modes (1, 1.59, 2.14, ...).
- **qF (Inharm)** adds (n - 1)^2 x qF x F: at 0.05, modes 2-5 moved up 13, 53, 117 and 208 Hz. The dial is 0 to 0.1.
- **sA (Tone)**, amplitude falling away from the first mode: 0 is bright (centroid 790 Hz with harmonic spread),
  1.5 halfway, 3 leaves the fundamental alone. Tone 100% is sA 0.
- **sB (Ring)**, bandwidth widening away from the first mode, so the upper modes die sooner: 0.1 already takes mode
  3 down 24 dB in the first 200 ms; past 0.3 only the fundamental is heard. Ring 100% is sB 0, 0% is 0.3.

**The three spectral peaks** (widths 12-14, amplitudes 15-17) are written at 50, an amplitude of 0, which the Guide gives
as no contribution. Until 2026-12-30 they were not written at all, so a drum kept what the last sound had there; below
0 with no width, a mode near the peak's 1 kHz can burst to full level as the sweep passes it. A drum made
before that is put right the first time one of its controls is moved.

## 7. Envelopes

Three envelopes - the strike, the sweep and the noise - are dual shape generators (`idSgTyp` 3): SG 1's a and b
are the strike and the sweep, SG 2's a the noise. A dual SG triggers on the finger's touch alone and runs one
cycle; its F and T columns are the a and b rates. Single-cycle SGs triggered by W (the first version) fired again
at note-off on the Osmose - a second strike at every release, measured 2026-12-18; with no trigger at all there
was none, and the dual SGs have none either. All three are the steep falling S shape (`wSteepDn`). The strike
lasts 1-30 ms (its rate on `MULT_1000`), the sweep and noise times share the subtractive envelopes' range and law.

## 8. The noise filter

The low-pass in bank 1 needs its B column: with none, B is 0 - full resonance - and the filter rings by itself
(a 919 Hz tone with harmonics, its cutoff dial doing nothing, 2026-12-18). The constant 1 there is no resonance,
as the subtractive template's bandwidth at Resonance 0. Strike Tone sets the cutoff, 0.2 to 16 kHz; a longer or
brighter strike puts more into the upper modes.
