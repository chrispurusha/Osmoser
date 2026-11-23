# subtractive.c notes

## 1. The layout

| Part | EaganMatrix |
|---|---|
| OSC 1, OSC 2 | Osc/Filter banks 1 and 2 |
| FILTER | Osc/Filter bank 3 |
| Pitch | formulas A and B in row Direct1, columns F1 and F2 |
| Shape | formulas C and D in Direct1 x B1/B2 (an oscillator's S column), W = 1.00 x m7 / m8 |
| Mixer | formulas E and F at rows OscFil1/OscFil2 x column In3, W = 1.00 x m9 / m10 |
| Cutoff | formula G in Direct1 x F3, W = 1.00 x10 x m11 |
| Resonance | formula H in Direct1 x B3, W = 1.00 x m12 |
| Output | row OscFil3 x SL and SR, the predefined W (gated: 1 while a key is down) |

Continuous controls are macros, so a dial sends two channel 1 messages and the formulas never change. Types are
s_Mat_Poke OscFilTyp pokes. Octave and Semi rewrite the pitch formula's X zero point.

## 2. Cutoff

Exponential on the dial, 20 Hz to 10 kHz; the macro carries the frequency over 10 kHz, so the formula's W x10
gives kHz (the F column is in kHz, User's Guide 6.2.2). 10 kHz is the most W x10 x a macro of at most 1 can reach;
x100 would allow more at a tenth of the resolution.

## 3. Resonance

The filter's B column is bandwidth: 1 is no resonance, smaller is narrower and more resonant (User's Guide 6.2.2).
Resonance 0..100% maps to B 1.00..0.01.

## 4. `pitch_formula()`

Measured on the Osmose (findings 2026-11-23): in kHz mode a formula's X follows the key only at or above its zero
point - below it the value holds (Below slider +1.00 mirrors instead, -1.00 holds). So the zero point is put at note
12, below every key: X is then the key's pitch 48 semitones up, 16 times, and two ancillary operations bring it
back - x 0.25 exactly, then x a macro holding 2^(transpose/12) / 4. Octave and Semi move that macro (m21, m22): -2
to +2 octaves fit a macro's 0..1, and octaves are exact. Measured: C2 65.4 Hz, C3 130.8, C4 261.6, C6 1046.5.

## 5. `macro_formula()`

W is constant 1.00 (SgW 0, HeightW 100) times a multiplier, scaled by a macro (ScaleW 1, SWMacr). The X sliders
are zeroed so X adds nothing.

## 6. `subtractive_send_template()`

Clears the matrix (ccMatOp 125), writes the eight formulas, the ten cells, every control's current value, and the
name "Osmoser Subtractive", which is how the header tells the template is loaded. The edit buffer only: nothing is
stored. Other parts of the previous preset (recirculator and convolution settings, master gains, banks A-C) are
left as they were.

## 7. GLOBAL: Pre, Post, Reverb

The preset's own channel 1 controls (HakenMidi.h ch1 Pre cc26, Post cc18, ReciMix cc24), raw 0..127 until their
laws are known. Sending the template sends them too, so the previous preset's gains and reverb mix no longer carry
over. Defaults Pre 53, Post 52 (a factory subtractive preset's) and Reverb 0.

## 8. Envelope times

Attack and decay are Single Cycle Shape Generators: one cycle of a ramp, so the stage takes 1/F seconds. The dial
is exponential, 10 ms to 10 s, and the SG's F column is W x100 x a macro (rate / 100 Hz). 10 ms is the shortest
because a macro is at most 1; the guide asks for SGs under 30 Hz for the best quality, so the shortest settings may
be rough.

## 9. The envelope formulas

| Formula | W | Ancillary 1 | Ancillary 2 | Where |
|---|---|---|---|---|
| T amp gate | gated; persistence = amp release | - | - | used by M |
| B' filter gate | gated; persistence = filter release | - | - | used by R |
| K trigger | gated | - | - | SG1 and SG3 T: they retrigger on each key, and are never stopped |
| I, J | 1.00 x100 x m13, m14 | - | - | SG1, SG2 F (attack, decay rate) |
| V | SG1, pulse at end | - | - | used by L |
| L | SG1 ramp up x 0.50 | - 0.5 | + V | SG2 T: negative while an attack runs, a pulse at its end, 0 after |
| M | SG1, ramp up | x T | - | the attack, times the release gate |
| N amp | SG2 ramp up x -1.00 x m15 (1-S) | + 1 | x M | row OscFil3 x SL, SR |
| O, P, A', Q, R | the same on SG3 and SG4 | | | R is x10 and uses B' |
| S filter env | SG4 ramp up x -1.00 x m19 ((1-s) amount) | + m20 (amount) | x R | adds to the cutoff, in kHz |
| G cutoff | 1.00 x10 x m11 | + S | - | Direct1 x F3 |

N = (1 - D x (1 - S)) x A x T, with D the decay SG ramping 0 to 1 and T the gate falling at the release rate.

## 10. Filter envelope macros

m19 = (1 - sustain) x amount, m20 = amount. Moving Sustain or Amount sends both.

## 11. Release

Persistence 0..100 on the gate formula T (amp) or B' (filter). Its law was measured (findings 2026-11-23): an
exponential fall whose time constant is 5 ms at 10, 0.11 s at 30, 0.38 s at 50, 1.2 s at 70, 3.0 s at 85 and 6.6 s
at 95. The dial shows the time to -60 dB, ln tau interpolated between those points (100 is extrapolated).

## 12. Recognising the layout

`kCells` lists every matrix cell the template writes; the template is written from it and `subtractive_matches()`
compares against it: those cells exactly, no others, and the three banks of types the panel offers. The name is
not consulted.

## 13. Reading back

Each control from the values the instrument holds, through the inverse of its law: types from s_Mat_Poke, shapes,
levels, cutoff, resonance, envelope times and the transposes from macros, the filter envelope's sustain and amount
from its two macros (amount = m19 + m20, sustain = m20 / amount), the releases from formulas N and S's persistence,
and Pre, Post and Reverb from channel 1.

## 14. Interpolation 0 on the envelope formulas

A formula's Interpolation smooths rises as well as falls. At the base record's 40 the amp was at 0.14 about 5 ms
into a 10 ms attack; at 0 it was at 0.48, as the dial says (20: 0.26, 10: 0.31; findings 2026-11-23). The
envelope formulas' inputs are smooth already (SG ramps and macros), so they run at 0.


## 15. Release edits are held back

A persistence edit is FormSel + one poke, and each FormSel makes the instrument send the whole formula back (about
80 messages). A Release drag therefore sends its latest value at most every 40 ms (`subtractive_tick()`), so the
instrument is not flooded and the last value always goes. The template writes the releases straight away.

## 16. Why the decay is built this way

Three behaviours of Single Cycle SGs, measured because the guide does not give them (findings 2026-11-23):
an SG at rest outputs its shape's END value (ramp up rests at 1, ramp down at 0); a stopped one (T < 0) restarts
from the start; "pulse at end" is a momentary pulse. A decay written as S + (1-S) x (ramp down) therefore sat at S
through the attack and jumped to full when the decay began - the "delay, then full level" the owner heard. Now
the decay SG is held stopped until the attack ends (its T is 0 while the key is down, -0.5 when it is up) and the
decay is 1 - D x (1-S) with D ramping up from 0.

## 17. Negative heights

With a Neg flag the instrument reads the value that follows as value/100 - 1 (measured): flag + 100 is 0, flag +
0 is -1.00. The decay terms are written as NegW, HeightW 0. (A factory formula's "NegBegX 1, VBegX 0" is -1.00.)
Formulas are written whole, flag before value, as the instrument's own order has it.

## 18. Release apart from decay

Persistence slows every fall of the formula it is on. On the amp formula it also stretched the decay (at 70, a
0.5 s decay crawled), so it moved to the gate formulas T and B', which only fall at key-up. For the release to sound,
nothing may reset at key-up: the attack SGs are triggered by the plain gate (retriggered by each new key, never
stopped), and the decay SG is reset at the next attack instead (its trigger is negative while SG1's ramp is below
1). Measured: a 200 ms decay to 50% unchanged at release persistence 70, then a smooth release with no retrigger
(captures release2.wav).

## 19. Volume

Channel 1 cc7, last in OUTPUT as every Alike's main volume. The configuration reply does not carry it, so it is
never read back: the panel's value is what Osmoser last sent.

## 20. Key depth

On the Osmose, W "finger down" comes at the first hint of key travel, so a gated amp sounded at full level on the
lightest touch (owner: stage vibration could trigger notes). Z is the key's depth - 0 at the top, 1 at the
aftertouch point about halfway down (User's Guide 9.1) - and factory presets take their level from Z squared.
The amp gate formula T is now W x (X + Y + Z) with X and Y off and Z squared from (1 - t) to 1.00: gate x
((1 - t) + t x Z^2), t the KEY DEPTH Level (default 100%; 0% is the plain gate). Its persistence is still the
release. Measured: 0 with no pressure, 0.24 at half, 0.99 at full.

## 21. Mono

POLY / MONO and the mono function are s_Mat_Poke idPoly (39) and idMonoFunc (46). MONO is polyphony 1 with
LEGATO (MonoLegatoT, 3), RETRIG (4) or RETRIG LIFT (5, also on returning to a held key) - the "T" functions follow
the most recent key. POLY restores the polyphony the sound had (read back), or 4. Measured: with LEGATO a second key
took over without restarting the envelope; with RETRIG it ran attack and decay again.
