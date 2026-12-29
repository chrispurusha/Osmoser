# subtractive.c notes

Since 2026-12-18 the pitch, envelope, key-depth and held-poke code these sections derive lives in
`templateParts.c`, shared with the FM editor (`templateParts.c.md`); the derivations stay here.

## 1. The layout

Rebuilt 2026-12-01 on what the factory analogue presets do (findings 2026-12-01).

| Part | EaganMatrix |
|---|---|
| OSC 1, OSC 2 | WaveBanks in Banks A and B (§24) |
| FILTER | Osc/Filter bank 1 (§26) |
| Pitch | formulas A and B in row Direct1, each bank's F1 column (and F2..F5 for further voices) |
| PW | formulas C and D in Direct1 x each bank's D column, W = 1.00 x m7 / m8 |
| Mixer | formulas E and F in Direct1 x each bank's A column, W = 1.00 x macro v / vi; banks A and B into the filter's In at 1; row Noise into In through formula E' (m9) |
| Cutoff | formula G in Direct1 x F1 (§2) |
| Resonance | formula H in Direct1 x B1 (§3) |
| Output | row OscFil1 x SL and SR, formula N (the amplifier, §9) |

Continuous controls are macros, so a dial sends two channel 1 messages and the formulas never change. The main
controls are on macros i-vi, the Osmose's own knobs (§25). Waves are s_Mat_Poke BankParam pokes, filter types
OscFilTyp and OscFilOpt pokes. Octave and Semi move the pitch formulas' ratio macros.

The amplifier stays a formula on the output cell rather than Z squared there with the envelope on the Multiply
row, as factory presets do it: the two are the same product, and this one was measured (§16-§20).

## 2. Cutoff

Exponential on the dial, 20 Hz to 10 kHz. The F column is in kHz (User's Guide 6.2.2). Macro i carries the cube
root of cutoff / 10 kHz, and the formulas cube it back: F' is i x i, G is 10 x i x F' plus the filter envelope S.
So the Osmose's knob turns like an audio taper (halfway is 1.25 kHz) and the panel's dial stays exponential.

## 3. Resonance

The filter's B column is bandwidth: 1 is no resonance, smaller is narrower and more resonant (User's Guide 6.2.2);
the ladders take 0..1 the same way round. Formula H is 1 - 0.99 x ii (NegW, height 1, then + 1), so macro ii is
the resonance itself and turning the knob up narrows the band. Resonance 100% is bandwidth 0.01.

## 4. `pitch_formula()`

Measured on the Osmose (findings 2026-11-23): in kHz mode a formula's X follows the key only at or above its zero
point - below it the value holds (Below slider +1.00 mirrors instead, -1.00 holds). So the zero point is put at note
12, below every key: X is then the key's pitch 48 semitones up, 16 times, and two ancillary operations bring it
back - x 0.25 exactly, then x a macro holding 2^(transpose/12) / 4. Octave and Semi move that macro (m21, m22): -2
to +2 octaves fit a macro's 0..1, and octaves are exact. Measured: C2 65.4 Hz, C3 130.8, C4 261.6, C6 1046.5.

## 5. `macro_formula()` and `scaled_formula()`

W is constant 1.00 (SgW 0, HeightW 100) times a multiplier, scaled by a macro (ScaleW 1, SWMacr). The X sliders
are zeroed so X adds nothing. `scaled_formula()` adds a height (with NegW, §17) and the two ancillary operations,
for cutoff, resonance and detune; both leave interpolation at its default, which smooths a knob's steps.

## 6. `subtractive_send_template()`

Clears the matrix (ccMatOp 125), writes the formulas, the cells, every control's current value, the knobs' names
(ConText, §25) and the name "Osmoser Subtractive". Pauses follow the clear, the bank types and each cell into the
filter's input (§27). The edit buffer only: nothing is
stored. Other parts of the previous preset (recirculator and convolution settings, master gains, banks A-C) are
left as they were.

## 7. GLOBAL: Pre, Post, Reverb

The preset's own channel 1 controls (HakenMidi.h ch1 Pre cc26, Post cc18, ReciMix cc24), raw 0..127 until their
laws are known. Sending the template sends them too, so the previous preset's gains and reverb mix no longer carry
over. Defaults Pre 52, Post 127 (now 100, below) since 2026-12-01 (owner: about -18 dB on the DAW; measured clean, crest factor 8.4
dB against 8.1 at 63/63, about 20 dB louder). Before that 63/63: measured with a 4-note chord, both oscillators at 0.8 and full
pressure, 12 dB louder than 53/52 with the same crest factor (13.3 against 13.6 dB) and harmonic balance; at 127/127
the master saturation crushed it (crest factor 1.6 dB). The reverb mix moved to FX (§38).
Post came down to 100 the same day: at 127 a high resonance distorted (owner).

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
| (W) | the predefined gated W, no formula since §39 | - | - | SG1 and SG3 T: they retrigger on each key, and are never stopped |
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

The amount is macro iii, an ancillary multiplier on R (the attack times the gate); m19 is 1 - sustain. So S =
(1 - D x m19) x R, the same shape as the amplifier, and each control moves one macro. (Before 2026-12-01 m19 was
(1 - sustain) x amount and m20 the amount.)

## 11. Release

Persistence 0..100 on the gate formula T (amp) or B' (filter). Its law was measured (findings 2026-11-23): an
exponential fall whose time constant is 5 ms at 10, 0.11 s at 30, 0.38 s at 50, 1.2 s at 70, 3.0 s at 85 and 6.6 s
at 95. The dial shows the time to -60 dB, ln tau interpolated between those points (100 is extrapolated).

## 12. Recognising the layout

`kCells` lists every matrix cell the template always writes; the template is written from it and
`subtractive_matches()` compares against it: those cells exactly, plus each bank's further voices (a pitch and a
detune cell per voice, in order, §24), nothing else; banks A and B WaveBanks with a wave the panel offers; a filter
type and option the panel offers. The name is not consulted.

## 13. Reading back

Each control from the values the instrument holds, through the inverse of its law: waves, filter type and slope
from s_Mat_Poke, voices from the matrix, PW, levels, detune, cutoff, resonance, envelope times, the filter
envelope's amount and sustain and the transposes from macros, the releases from formulas N and S's persistence,
and Pre, Post and Reverb from channel 1.

## 14. Interpolation 0 on the envelope formulas

A formula's Interpolation smooths rises as well as falls. At the base record's 40 the amp was at 0.14 about 5 ms
into a 10 ms attack; at 0 it was at 0.48, as the dial says (20: 0.26, 10: 0.31; findings 2026-11-23). The
envelope formulas' inputs are smooth already (SG ramps and macros), so they run at 0 - except the amplifier N itself, whose output steps (§61).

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

## 24. WaveBank oscillators, voices and detune

The factory analogue presets' usual oscillator (findings 2026-12-01). A WaveBank's eight columns are A (amplitude;
0 generates nothing), F1..F5 (one wave each, in kHz; an empty column is one wave fewer), D (duty: 0 normal, a 50%
square for Square, a pulse above) and oD or W (User's Guide 6.8). BankA/BankB 5 selects it; BankParam picks Saw 0,
Square 1, Triangle 2 or LeCaine 3, and defaults to Square, so the template always writes it.

Voices 2..5 each add the bank's pitch formula on Direct1 and a detune formula on the Multiply row in the next F
column. The Multiply row scales the column: voice k plays at pitch x (1 + d_k x iv), d = +3%, -3%, +1.2%, -1.2%
(formulas G'..J', height x 0.1 x macro iv, + 1). Detune 100% puts the outer voices about 51 cents out. Fewer voices
write 0 into the cells they leave; the template writes only the cells it needs, the matrix being clear.
The waves add, so more voices is louder.

## 25. Macros i-vi and the knobs' names

Factory presets put their main controls on i-vi, which the Osmose's own knobs play, and name them in the ConText
stream as name_tag pairs (g1 and g2 name v and vi), with a category line and an author line. The template's: i
Cutoff, ii Resonance, iii Env Amt, iv Detune, v Osc 1, vi Osc 2. Each is a control whose macro law reads sensibly
on a knob: cutoff cubed (§2), resonance through 1 - 0.99 x ii (§3). Envelope times (a rate, 1/time) and release
(persistence, not a macro) would not; the Overlay Guide's way to put a release on a macro is Blend into a secondary
persistence.

## 26. Filter type and slope

OscFilOpt is the cascade (0..3: x1..x4) for the plain filters, 12/24/36/48 dB for the 2-pole ones and 6/12/18/24
for LP and HP 1-pole; for the ladder (OscFilTyp 19) it is the variant, 0 transistor, 1 diode, and the slope does not
apply (HakenMidi.h; User's Guide 6.2.2, 11.2). So LADDER and DIODE LADDER are types of their own and Slope shows
24 dB for them.

## 27. Pauses after rewiring

Measured 2026-12-01: in a template sent at 1.1 ms a message, everything after the cells routing banks A and B and
the noise into the filter was lost - the remaining cells and the first control pokes - while the controls further
on, the ConText and the name arrived; twice running, the same cells. Sent alone, a lost cell landed. The instrument
seems to rebuild its voice when a source is wired in, and a few milliseconds later goes deaf for somewhere between
300 and 600 ms. Those three cells go last and back to back, then 800 ms with nothing sent; the same pause follows
the matrix clear and the bank types. Even so the third routing cell is often lost (the spell starts sooner some
times than others, and it can run past 800 ms: once nothing after the pause arrived), which
`subtractive_send_missing()` mends (§28). So since 2026-12-01 every value, the ConText and the name go before the
routing cells, which are the very last thing sent. Three whole templates sent back to back left the
haken port silent until the Osmose was restarted (owner, 2026-12-01): send one, check it, then mend.

The bank types (with Bank C the summed delay and its memory size, §33) reallocate the delay memory and are followed
by 2 s; the mend sends them only if the read-back shows them wrong, since re-sending them deafened the instrument
just as the missing cells arrived.

Addendum 2026-12-03: `BANK_PAUSE_MS` is 500 ms, down from 2000, after one upload with the value check (graphics.c notes §17) showing nothing lost. Put it back if a bank type change is ever lost.

Addendum 2026-12-18: no pause after the matrix clear - the formulas follow it straight away. Three subtractive
templates sent alternately with three FM ones (so the bank and oscillator types changed every time) all landed at
the first check, every formula as written and the value check clean; 6.6 s each, with the 0.8 ms pace (hakenMidi.c
notes §3). The pause after the bank types stays: they move the delay memory.

## 28. `subtractive_send_missing()`

After a template, the configuration reply is checked; if it does not match, only what it shows missing is sent:
the bank types and filter type, each absent cell and the voice cells, every control's value again, and last each
absent routing cell on its own with a pause after it.
Sending the whole template again could not work: it clears the matrix and meets the same deaf spell.

## 29. The attack trigger is the plain gate

K was gate - 0.5, so the attack SGs were stopped at key-up (notes §22's reason: to rest at 0 for the next note).
Measured 2026-12-01: that restarted the decay at key-up - the level stepped up by 1/sustain (+2.9 dB at sustain
0.70) as the release began, a click on every note-off. The decay SG's trigger C' also subtracted the half-gate U,
which drops to 0 at key-up. Now K is the plain gate (0 at key-up neither stops nor starts an SG) and C' subtracts a
constant 0.5 (SG1 x 0.5 - 0.5 + pulse at end): negative through the attack, a pulse when it ends, 0 after - through
the release too. Measured: the release falls smoothly from the sustain level, and a repeated note's attack still
ramps up from the release tail. U is no longer written.

## 30. Aftertouch (Y) and key depth (Z) on the cutoff

The factory analogue presets' commonest touch roles (findings 2026-12-01). Formula M' on the cutoff column's
Multiply row is 1 + K' + L': K' = 3 x m26 x Y (Y linear over its whole range), L' = 3 x m27 x Z squared. The
Multiply row scales the whole column (User's Guide 9.2: column value = sum of rows x the Multiply formula), so each
can raise the cutoff up to x4, two octaves, the filter envelope with it. Measured: at cutoff 0.3 the brightness rose
from 524 Hz to 810 Hz with Z (full pressure, amount 0 then 1) and to 813 Hz with Y (cc74 127).

## 31. Vibrato (the LFO)

SG5, continuous cycle, sine shape (-1..1), its F column N' = 10 Hz x m23 (0.1-10 Hz, exponential on the dial), its
T the predefined W, so it restarts with each note. O' = SG5 sine x 0.06 x m24; P' = the same x Y x m25; Q' = 1 + O'
+ P' on the Multiply row of each WaveBank's F1, and the detune formulas end x Q' so further voices follow. Full
depth is about a semitone. Measured at full depth, 5 Hz: -117..+87 cents at about 4.7 Hz.

## 32. Glide

The pitch formulas' interpolation, 40 (the instrument's default) at 0% to 100 at 100%. A held poke like the
releases (§15). Measured at 100, mono legato C to G: the pitch approached the new note with a time constant of
about 1 s. Being a smoothing of the formula, a voice also glides into its first note from wherever it last was.

## 33. Delay

Bank C as SummedDelay (BankC 1), memory 50 ms x 2^5 = 1.6 s (TimeSel 5), wired as the factory delays are
(Explorations' Dune, ChainSaw2, Portabella): the filter row after the amplifier (formula N) into C1, the input; the
Bank C row back into C1 (feedback, S'); Direct1 into C2, the delay time as a fraction of the memory (R'); the Bank C
row, the delay's output, to SL and SR (mix, T'). The two cells into C1 count as routing cells (§27).

Time is exponential on the dial, 10 ms-1.6 s, macro m28 = time / 1.6 s. Sync sets m28 to the note's length at 120
BPM (a quarter is 0.5 s) and makes R' divide by the MIDI clock ancillary value (aDivide by aTimeCk), which is 1.0 at
120 quarter notes a minute (User's Guide 9.2) - so the instrument follows the tempo itself. Measured: with no clock
arriving the clock value is 1.0, so Sync plays at 120 BPM rather than dividing by zero. Whether clock reaches the
formula depends on the Osmose's global MIDI I/O "ext clock source" (usb play / usb haken / din, Osmose Preset
Cookbook "Midi Clock"); clock sent on each of its five ports moved nothing on the owner's instrument (2026-12-01).
Read back, Sync is on when R' divides and m28 matches a note value.

## 34. The delay's feedback and mix are divided by the polyphony

Every voice runs every matrix cell, idle voices too, and the summed delay adds all their inputs; so feedback and
output both came out x polyphony (measured: at polyphony 4, mix 0.6 gave an echo 8 dB over the dry note and feedback
0.475 grew x1.8 per repeat, a runaway). S' and T' are W x 1/polyphony (ScaleW wDivPoly) times their macro as an
ancillary. Measured since: repeats 250 ms apart falling 6.3 dB each at feedback 0.475 (-6.5 expected), the tail
going on after the note.

## 35. Key tracking

The base cutoff is multiplied by (key / middle C) ^ amount, through F' (i squared), whose second ancillary was
free: F' = i x i x Q. L is the pitch formula with no transpose (x 0.25 twice, the key's frequency in kHz); Q = 3.8
x L, raised to the power m33 (aPow), so 0% is x1 and 100% tracks the key one to one. The filter envelope is added
after it, untracked. Measured at 100%: two octaves apart the cutoff went x4.00, and C4 read 2.10 kHz with the dial at
2.1 kHz.

## 36. The LFO on the cutoff and the pulse width

SG5 also drives U = SG5 x 0.75 x m31, added in K' (aftertouch's term, whose ancillary was free), so the cutoff's
Multiply row runs 1 +- 0.75 at full; and U' = SG5 x 0.45 x m32, added to both PW formulas (a negative duty reads as
its positive, User's Guide 6.8). The shape is each reading formula's ShapeW, so Shape pokes O', P', U and U'; SINE
and SQUARE are offered, both -1..1 (the others are 0..1 and would shift the pitch). Measured: the cutoff multiplier
swung 0.85-2.35 about 1.6 at 2.5 Hz.

## 37. A little interpolation on the amp gate

Factory formulas mostly run interpolation 1-6, not 0. The amp gate T, which carries the key's depth, now has 4, to
smooth steps in Z; the attack and decay formulas stay at 0 (§14).

## 38. Reverb

The recirculator, SHORT (R_shortRev 0) or LONG (R_longRev 6) reverb, idNoRecirc 0. Its six dials are channel 1
cc20-23 and cc95-96 - R1 diffuse, R2 damping, R3 darkness, R4 decay, R5 pre-delay, R6 HPF (User's Guide 8.3.1) - and
the mix cc24, all raw 0..127 as the instrument holds them and read back from the configuration reply. The echo types
are left out: Bank C is the delay. Measured: a tail from -65 to -84 dB over 2 s at mix 80.

## 39. Formulas merged to make room (2026-12-01)

The EaganMatrix has 44 formulas and the template had used 43. Three merges change nothing audible:

- The attack SGs' trigger K was the plain gate (§29), which the matrix offers as its predefined W (MatVal 45); the
  SG1 and SG3 T cells hold W now.
- Vibrato: Q' is the sine x depth itself, + P' (aftertouch vibrato) as its first ancillary and + 1 as its second;
  O' is gone. The LFO shape is read back from Q'.
- Cutoff multiplier: L' (key depth) is 3 x m27 x Z squared + K' + 1 and sits in the cutoff column's Multiply row; M'
  is gone.

Measured after: vibrato multiplier 0.944-1.058 at full depth, cutoff multiplier 1.6 at full Z and Key Depth 20%,
release falling smoothly from the sustain level. Free formulas now: K (11), M' (35), O' (37), V' (44).

## 40. Releases on macros (Blend)

A formula's Blend (psMacro) moves it from its primary values to its secondary ones by a macro. Measured on the amp
release (M), 2026-12-01: it blends the *settings*, not the two outputs - at blend 0.5 between persistence 10 and 85
the release was one clean exponential (about 25 dB/s, persistence ~47). So M and R carry persistence 0 primary,
95 secondary (100 never let a note go: a read-back of 1.0 left notes hanging), and macro iv (amp, the Osmose's fourth
knob) or m35 (filter) is the release: persistence = 95 x macro, the old dial law (§11). No formula is spent, and a
drag no longer selects formulas (§15). Measured at 0.3: 84 dB/s, 0.71 s to -60 dB. Detune moved from iv to m34.

## 41. Envelope curves

The attack and decay are readings of SG ramps, and each reading has its own shape: LINEAR (ramp up), GENTLE and
STEEP (the S shapes that end high, HakenMidi.h ENDHI). Curve pokes ShapeW on M and N (amp) or R and S (filter);
the SGs' timing and the decay trigger, which read the plain ramp, are unchanged. Read back from M and R.

## 42. Voices (polyphony)

POLY's polyphony is a choice (2, 3, 4, 6, 8, 12), read back to the nearest; the instrument's expansion flag
(OkExpPoly) is kept as read. MONO is polyphony 1 with expansion off.

## 43. Mono priority

MonoFunc 3-5 (LEGATO, RETRIG, RETRIG LIFT) follow the most recent key; 6-8 are the same with the deepest key's Z
(HakenMidi.h MonoLegatoTZ...). Priority LAST / LOUDEST adds 3.

## 44. Blocks and formula roles

Beyond the core (oscillator 1, the filter, both envelopes, noise, reverb) the template is made of blocks, each with
an On button: OSC 2, OSC 3, UNISON, LFO, CUTOFF MOD (touch, key tracking, the mod slider), DELAY and FILTER 2 (with
its routing as a further bit). Formulas are roles, each with a slot of its own (role n is formula n + 1), so the 44
roles fit the EaganMatrix's 44 formulas exactly and a block switch moves nothing; a role whose blocks are off is
not written (formula 0 is never sent, and "first + k" uses are guarded - unguarded, the detune formulas once
landed on formulas 1-3 and broke oscillator 1). The cells come from a table with each cell's blocks (and blocks it
must not have, for filter 2's routing). Which blocks are on is written to macro m48 as mask + 1; a read-back lays
out the layout m48 describes and requires every one of its cells and nothing else. The budget check refuses an On
that would need more than 44 formulas, with an alert - none can now, but blocks to come will.

## 45. Oscillator 3

Osc/Filter bank 2 as DSF, integrated DSF or PWM (OscFilTyp 0, 1, 18), its S column the shape or pulse width, its
own pitch formula with Octave and Semi (m36), shape (m37) and level (m38, on its routing cell into the filter).
Vibrato on its F column when the LFO is on. Measured alone: 261.7 Hz an octave under oscillator 1.

## 46. Formula checks

See graphics.c notes §12 and hakenProtocol.c notes §4.

## 47. Filter 2

Osc/Filter bank 3, SERIES (filter 1's row into its input; its row, not filter 1's, to SL, SR and the delay) or
PARALLEL (the sources into both; both rows out). Its cutoff is filter 1's whole cutoff (envelope, key tracking,
touch) x 2^offset, offset -3..+3 octaves on m39; it uses filter 1's resonance formula, which is what freed the
44th slot. Measured: series darker than filter 1 alone, parallel 3 dB louder.

## 48. Values after a template

`value_messages()` is every non-structural control's value and m48; it follows a landed template or switch, and
every mend.

## 49. Block switches without a matrix clear

`subtractive_change_layout()`: the formulas rewritten in place, only those whose values change, then the mend
against the last read-back - cells not in the new layout cleared, the structural settings that differ (each alone:
re-sending an unchanged bank type reallocates the delay memory and deafens the instrument for seconds), missing
cells paced 300 ms apart, the values, the routing cells last. Every matrix write costs the instrument a moment: a
cell whose Row message is lost lands its Col and MatVal on the row before (seen: noise into the cutoff column).

## 50. The mod slider (superseded by §56)

The Osmose's mod slider acts as pedal 2, whose controller is the s_Mat_Poke Pedal2 setting; it was cc13 (macro ii,
resonance). The template points it at cc43 (m10) and adds m10 into the cutoff multiplier through K's second
ancillary, L's constant becoming 2: the slider down (-1) leaves the cutoff where the knob puts it, up raises it x3
(about 1.6 octaves). It works with the CUTOFF MOD block on. The template sets m10 to -1 (slider down).

## 51. Voices, expansion and the delay memory

Measured 2026-12-01 (owner: repeated notes on one key, some silent in POLY, never in MONO), 30 notes 250 ms apart
on one key: with polyphony expansion on (OkExpPoly 1, the factory default) or 8 voices, a third to a half of the
notes made no sound; 4 voices without expansion, all 30. The cause was the delay's memory: at 1.6 s (TimeSel 5) it
took the memory the voices' WaveBanks share with it, and voices that did not get it were silent. At 800 ms
(TimeSel 4) 8 voices play whole, and 4 with expansion; 8 with expansion (about 24 voices) still lose half. So the
delay memory is 800 ms (the Time dial ends there, and the 1/2 sync value is gone - it would pass 0.8 s below 150
BPM), expansion is always off, and Voices offers 2, 3, 4, 6, 8.

## 52. What costs DSP

The heartbeat's UsgDisp (cc114) is 32 x DSP + usage in 4% units, for DSPs 1-3 (graphics.c notes §14). Measured on
the template with oscillators 1-3, LFO and CUTOFF MOD on:

| | DSP 1 | DSP 3 |
|---|---|---|
| 4 voices, delay and reverb on | 56% | 48% |
| reverb off (idNoRecirc 1) | 56% | 40% |
| delay block off | 52% | 48% |
| 8 voices, delay and reverb on | 96-100% | 60% |
| 8 voices, delay off | 88-92% | 60% |

DSP 1 carries the voices (about 10-12% each in this layout), so 8 voices with every block on is at its limit;
DSP 3 carries the shared parts - the recirculator about 8%, the summed delay about 1% of DSP 1 per voice plus its
memory. DSP 2's reading wandered between 0 and 44%. A factory preset ("abyss lands") had all three DSPs at 92-100%.
Delay and reverb are off by default (owner: external effects); the reverb's On sets idNoRecirc, so off costs
nothing.

## 53. Key depth sensitivity and curve

The amp gate T takes Z (the key's depth) through its own sliders: Sensitivity moves the end of Z's range (HEndZ,
in twelfths) from 12 - full level only at the aftertouch point - to 3, a quarter of the way down; Curve is the Z
transfer, SOFT (squared, as before), LINEAR or HARD (square root). Both are held pokes on T like Level (§20), read
back from T. No formula is spent.

## 54. Filter types and slopes

Type is LP, HP, BP, NOTCH, LP SHELF, HP SHELF, LADDER, DIODE LADDER; Slope is 6, 12, 18, 24, 36, 48 dB.
`filter_pokes_for()` maps the pair: LP and HP at 6 and 18 dB are the 1-pole filters (LP1/HP1 cascaded x1 and x3),
12/24/36/48 the 2-pole cascades x1..x4; BP, notch and the shelves have only 2-pole steps, so 6 and 18 round up to
12 and 24 and the button shows what runs. The ladders cannot be cascaded (User's Guide 6.2.2): Slope shows
"24 fixed". `filter_choices_for()` is the reverse for a read-back (a 1-pole x2 reads back as 12 dB and is
written as the 2-pole x1 when next sent).

## 55. Fine tune

Each oscillator's transpose macro (m21, m22, m36) carries octave, semitones and a fine tune of +-50 cents, so
Fine costs no formula; a read-back takes the octave, then the nearest semitone, and leaves the rest as Fine.

## 56. The mod slider is Mod, macro vi

The Osmose's mod slider acts as pedal 2, which drives the controller named in s_Mat_Poke Pedal2 (it was cc13, macro
ii - hence the slider moving the resonance). Pointed at cc43 (m10, a 14-bit macro's coarse byte) it did nothing;
the pedal targets the engine accepts are the 7-bit controllers (sustain, sostenuto, post gain, the reverb dials,
macros i-vi). So knob vi is now Mod, a cutoff offset, Pedal2 is cc17, and the slider and knob vi both drive it;
oscillator 2's level moved to m11, panel only. K's second ancillary adds vi (0..1) and L's constant is 1 again, so
Mod raises the cutoff up to x2 (an octave). Measured: the cutoff multiplier 1.08 -> 2.00 as the owner moved the
slider. The panel shows it as CUTOFF MOD "Mod (vi)". Works with the CUTOFF MOD block on.

## 57. LFO rate default

6.03 Hz (owner), dial 0.89 on the 0.1-10 Hz exponential law.

## 58. Mod To: cutoff or envelope amount

The mod slider (macro vi) used to be added to the cutoff's dial value, which moved the cutoff by about two times at
most. It now goes in through the cutoff formulas' Z input: `idZMacr` set to a macro REPLACES the formula's Z component
with that macro's value (measured on the instrument: cutoff 0.96 kHz with the slider down, 10.6 kHz up, key held), so
the slider spans the formula's whole Z range, roughly ten times. Mod (vi) on the FILTER section is its depth.

Mod To ENV AMT moves the slider to the filter envelope instead: the envelope's R formula takes Y from the Env Amt
macro and Z from Mod, summed (FormOp W x Sum), and the cutoff formulas drop their Z. The choice is read back from
the cutoff formula's `idZMacr`.

Formula values shown by formFloat change only while a key is held; a reading with no key down is the last one.

## 59. Stack

Each oscillator's Stack (it was called Voices) is how many copies the unison block lays out, detuned by Detune. It
does nothing while UNISON is off, which made it look stuck, so choosing 2 or more switches UNISON on: that is a block
switch, with its budget check, and lays the stack out in the same step.

## 60. A fresh template

Send Template and the replace confirmation start a new sound: every control goes back to its default first
(`panel_reset()`), rather than sending whatever the panel last read from another preset. The master settings the
panel does not show are put to neutral in the template too - Audio In, Round Rate, the EQ mix and the compressor
mix (cc19, 25, 85, 93) - so nothing of the previous sound's processing remains. Block switches, mends and the
automatic re-sends keep the panel's values.

## 61. Interpolation 4 on the amplifier

The amplifier formula N is applied once per millisecond, and with interpolation 0 (§14) each update is a step: a
fast attack climbs in a few such steps and each one clicks (findings 2026-12-01). N alone now has interpolation 4
(`AMP_INTERP`): it smooths the steps without lagging the attack the way the default 40 did. The click above 5 kHz
fell from about -60 dB to -79..-94 dB, with the note at -15 dB; 3, 6 and 12 measured much the same. The SG and
gate formulas feeding N keep their own settings.


## 62. The envelope drawings (2026-12-12)
AMP ENV and FILTER ENV each draw attack (to full), decay (to the sustain), the held sustain and release (to nothing)
beside their dials. Times are the dials' own: attack and decay by notes §8's law, release by the persistence's
measured time constant (notes §11), so the drawing agrees with the values the dials show. The Curve choice and the
filter's Amount are not drawn: the curve as linear attack and falling decay/release, the filter envelope at full
height.

## 63. Read-back of switched-off blocks, and choice defaults on a step (2026-12-18)

Osc 2's wave, Osc 3's type and Filter 2's type and slope are sent only while their block is on (a block switch sends
nothing for a block that is off), so while it is off the instrument holds whatever an earlier sound left there. The
read-back takes them only when the layout read has the block, so switching a block off and on again brings back the
panel's own setting, not the leftover.

A choice's default must be one of its steps: `index / (count - 1)`. Voices defaulted to 2/5 = 0.4 over four steps,
which sends 4 voices but reads back as 0.5, so every value check flagged it.

Addendum 2026-12-18: Filter 2's Routing is a block bit too (series), which the layout clears while Filter 2 is off,
so the read-back turned a SERIES choice into PARALLEL - unheard until Filter 2 came back on. The read-back now leaves
Routing as the panel has it while Filter 2 is off (the value check had shown it: control 70 sent 1, holds 0).

## 64. LeCaine is wired differently (2026-12-29)

A LeCaine WaveBank's columns are A1, A2, A3, A4, A5, A8 (the amplitudes of square waves at those multiples of the
fundamental), D (duty) and F (User's Guide 6.8.1), where the other three waves have A, F1..F5, D and oD. Changing only
BankParam put the pitch into A2 and nothing into F, so LECAINE was silent (GitHub issue 6). Now it is a wiring of its
own: the pitch and vibrato cells move to F, and each harmonic gets the oscillator's level on Direct1 and a decimal
constant, 1 / its number, on the Multiply row. PW is D as before. There are no further waves to stack, so Stack is off
and keeps its setting for the next wave.

Which oscillators are LeCaine goes in m48 with the blocks (§44), as two more bits. Switching to or from LECAINE is a
layout change (§49); between the other waves it is still one poke. A template saved with the old silent LECAINE is
still read as ours, and is wired properly at the next layout change.
