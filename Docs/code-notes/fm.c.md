# fm.c - notes

The longer comments for `src/fm.c` and `src/fm.h`, numbered; the code refers here as `// notes §k`.

## 1. The layout

Four operators, each a DSF oscillator in Osc/Filter banks 1-4 (`OscFilTyp` DSF, option 0): a pure sine, with a
per-operator Bright in the B column that adds the DSF's own partials (S up to 0.9) - only while it is above 0 (§9). Each operator has an F column (its pitch formula), a B column (Bright) and an In column - phase modulation,
where 1.0 is a whole cycle (2 pi rad). A modulator's row goes into another operator's In column; a carrier's row
into the master's SL and SR. SGs 1-2 are the amplifier envelope and SGs 3-4 the mod envelope, single-cycle, made
exactly as the subtractive editor's (`subtractive.c.md` §9, §16, §18). The recirculator is off (idNoRecirc), the
mod slider drives vi (idPedal2), and the audio input, rounding, EQ and compressor mixes are zeroed as in the
subtractive template (`subtractive.c.md` §60).

Formulas are fixed roles A onwards, 30 in all whichever the algorithm, so a switch rewrites only the four level
formulas. The User's Guide's Simple FM tutorial frequency-modulates (the modulator into the carrier's F column);
phase modulation through the In column keeps the carrier's pitch where it is when the index rises, which is what
an FM instrument's ratios assume.

## 2. Algorithms

Eight, from a stack (4>3>2>1) to four carriers; each is the set of carriers and, per operator, the operators it
modulates. Operator 4 feeds back into its own In column in every algorithm. The algorithm is a layout, not a value:
changing it lays out the cells again, rewrites the level formulas (skip-unchanged, so only the ones that differ),
and then `fm_send_missing()` mends the cells - those not in the new layout cleared, the new routing cells added one
at a time with the rewire pause (`subtractive.c.md` §27).

Macro m48 says which layout the edit buffer holds, as a word over 0x2000: 0x1000 + the algorithm + 8 x the Bright
mask (§9). The subtractive
editor's words are 1-256 (its block mask + 1), so neither mistakes the other's. `fm_matches()` reads the word, lays
out that algorithm, and accepts only if every cell is there and no other, and the four banks are DSF and the four
SGs single-cycle.

## 3. The knobs

i Index, ii Feedback, iii Env Amount, iv Amp Release (the release's Blend macro, `subtractive.c.md` §40), v Op 2
Level, vi Mod - the Osmose's own knobs, named in the ConText stream as factory presets do (`subtractive.c.md` §25).
Op 2 is on v because in most algorithms it is the first modulator, so v is the brightness knob.

## 4. Ratio and fine

Each operator's pitch formula is 16 x the key x its ratio macro (`templateParts.c.md` §2), so the macro is
ratio x 2^(fine / 1200) / 16. Ratios are 0.5 and 1-14, fine +/-50 cents; the largest, 14 at +50 c, is 14.4, inside
16. The read-back takes the nearest ratio on the list and the rest as fine.

## 5. Levels, index and feedback

A carrier's level formula is its level macro x the amplifier envelope, at a height of 1 / the number of carriers so
that four carriers at full do not clip. A modulator's is its level macro x the mod envelope's share (§6) x the
index: the index formula is macro i plus macro vi (ZMacr puts vi in Z, as the subtractive cutoff's Mod,
`subtractive.c.md` §58). At full, a modulator moves its target's phase by a whole cycle - an index of 2 pi in the
textbook's terms. Feedback is operator 4's row into its own In column through a formula at height 0.2 x macro ii: a fifth of a cycle
(1.26 rad) at most. Measured 2026-12-18 (findings): the self-modulated sine is clean up to 0.175 of a cycle, has a
light hash 26 dB down at 0.2 - a bright saw, h2-h8 at -8.5, -12.7, -15.7, -21.9, -25.5 dB - and is mostly noise by
0.225, so the dial ends at the edge, as an FM synth's top feedback does.

The In column's law, 1.0 = 2 pi rad (User's Guide 6.2.1), was confirmed with the carrier at ratio 4 and the
modulator at 1: the first sidebands at Index 0.02, 0.05 and 0.1 were -24.4, -16.3 and -10.0 dB, where J1/J0 at
2 pi x Index gives -24.0, -16.0 and -9.6. The carriers' 1 / count height holds four in-phase carriers at full to
one carrier's peak.

## 6. The mod envelope's share

Env Amount a blends the mod envelope E into the modulators: 1 - a + a x E. At 0 the modulators play at their
level throughout; at 1 they follow the envelope. Two formulas: a x E, then -a + 1 + that part (ancillaries apply in
order).

## 7. The send

As the subtractive template's (`subtractive.c.md` §27): the matrix cleared, the formulas whole in three batches
under the message size straight after it, the oscillator and SG types with a 100 ms pause, the plain cells paced 30
ms apart, the values, the knob names and preset name, and the routing cells last. The FM template moves no delay
memory, so its type pause is 100 ms, not the subtractive's 500: measured 2026-12-18 with no clear pause and 100 ms
after the types, six sends - three over the FM types, three over the subtractive layout's - all landed whole at
the first check with every formula as written (5.5-5.8 s).

The instrument rebuilds its voices after the types (when they change, at least): it sends All Sound Off on
channels 1-4 and MatOp 125, 119 by itself (graphics.c notes §23).

## 8. Values

What `fm_send_values()` sends after a template: every control the formulas do not carry - macros, the play mode,
the gains. The algorithm, the envelope curves, key depth, glide and the voice settings live in formulas or are
sent with the structure, and so are left out.

## 9. Bright, and the B cell

A DSF whose S column holds a cell is never a pure sine, even when the formula there reads 0 (watched with formFloat:
-7.6e-37): it plays harmonics 26 dB apart (S about 0.05), and a negative S changes nothing. Only an empty S column
gives the pure sine, which the User's Guide calls the optimised case. So an operator has its B cell only while its
Bright is above 0. **Any matrix cell written cuts the sound for 200 ms** (measured 2026-12-30: a cell in, a cell out,
even the same value again; a macro cuts nothing), so the two ways differ:

- Bright leaving 0 writes the cell at once (one plain cell, no pause - not a routing cell), with the layout word. On a
  held note that is still one gap.
- Bright returning to 0 only moves its macro, and the cell stays: about what 1% sounds like. `fm_silent()` clears it once
  no key is down and the amplifier's release and a second more have passed (`hakenMidi.c.md` §20), and the sine is then
  pure. Bright raised again before that needs no cell, so no gap.

There is no layout change and no check round. `gBrightLeaving` holds the operators waiting; a layout change keeps their
cells, another sound in the edit buffer forgets them. m48's word carries the mask:
0x1000 + algorithm + 8 x mask, where bit k - 1 is operator k. Measured: Bright 0 a pure sine (nothing within 60 dB),
0.5 harmonics 4.6 dB apart, and back to 0 pure again, the layout recognised throughout.

