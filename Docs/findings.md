# Osmoser - findings

What has been learned, with dates. Newest last.

## 2026-11-23 - first contact

On the owner's Osmose, firmware 10.52, with `tools/osmose_probe`:

- **Five MIDI ports**: "Osmose 49 play", "sound engine", "din interface", "daw control" and "haken". The haken port
  answers the Haken protocol, for sending and receiving.
- **Identity**: CVCHi 24 is hardware field 6, Osmose; VersHi 8 / VersLo 28 is firmware 10.52.
- **cc109 16 (configuration)** returns, in order: hardware and version, polyphony (PolyTrad/PolyDsp 12), channel 2
  RPN/NRPN settings, the ConText stream (macro names, category codes, author), every channel 1 control and all 90
  14-bit macros, the matrix as Row/Col/MatVal, the formulas, the Mat_Poke, Conv, GraphT0/T1, Kinetic, BiqSin and
  Thumbnail streams, and last the Name stream with its slot (BankH 126, program 1). Complete and in documented form.
- **cc109 32 (user names)**: Sys stream, then beginUserNames (54); an AnlysName per analysis slot; then 128 user
  slots as Name, ConText, BankH 0, BankL 0, program n; endUserNames (55); then the current configuration again.
  Slot 0 held the preset playing ("abyss lands"); slots 1-127 were empty ("-").
- **cc109 39 (system names)**: beginSysNames (49), a single empty entry, endSysNames (40), then the configuration.
  The Osmose's own presets are not in the EaganMatrix memory.
- **A heartbeat** about once a second whatever is asked: ch16 EdReply 24, LedAes 1, UsgDisp 55/87/121 (DSP load,
  presumably), LpDetect and ch1 cc82. A reader must not wait for silence including these.

## 2026-11-23 - writing

- **The edit buffer takes live writes**, each read back with Task 16 and changed: a s_Mat_Poke (OscFilTyp3
  band-pass 7 to low-pass 5), a matrix cell (row 0, column 18, formula J to K: Row, Col, MatVal on ch16) and a
  whole template (MatOp 125 clear, eight formulas, ten cells, six macros and a Name stream, about 1,400 messages
  in one go, no pacing).
- **Selecting a formula (ch16 cc34 n) makes the instrument send it back** as a Form_Poke stream: every id, in a
  fixed order (the order `hakenProtocol.c` writes them in).
- **The configuration reply does not carry the formulas**, only the Thumbnail stream; formulas are read one at a
  time by selecting them.
- **Writing a Name stream renames the edit buffer**, and the next configuration reply reports it.

## 2026-11-23 - envelopes and watching a formula

- **Watching a value**: select a matrix point (ch16 Row, Col, then MatOp 127), then MatOp 108 (formFloat) streams
  the point's formula as s_Float (stream 10) about ten times a second, and MatOp 106 (colFloat) the column's value;
  107 stops it. MatOp 108 straight after FormSel, without selecting a point, sent nothing.
- **Notes can be played over the haken port** (91 3C 64 / 81 3C 00): the instrument reports them back on its own
  MPE channel, transposed up an octave (72).
- **The subtractive envelope**, read with formFloat on the amp formula: 14 ms attack, a straight decay to 0.70 over
  ~0.3 s, sustain 0.6999 held, and on release an exponential fall. SG "pulse at end" does start the decay SG when
  the attack ends.
- **Persistence's law**, from the release at six settings (ratio per 100 ms, so time constant tau):

| Persistence | Ratio / 100 ms | tau |
|---|---|---|
| 10 | ~0 | ~5 ms |
| 30 | 0.411 | 0.113 s |
| 50 | 0.766 | 0.375 s |
| 70 | 0.918 | 1.16 s |
| 85 | 0.967 | 2.97 s |
| 95 | 0.985 | 6.59 s |

## 2026-11-23 - pitch, attack, dropped messages

- **X in kHz follows the key only at or above the formula's zero point.** Formula A's value by note: with the
  Below slider -1.00 (NegBegX then VBegX 100) every note below the zero point gave the zero point's pitch; with
  +1.00 the pitch rose going down; sending VBegX before NegBegX stored the flag without applying it. With the zero
  point at 0 every key tracked, 60 semitones high (note 42 gave 2.96 kHz). Hence `pitch_formula()`'s zero point 12
  and x 0.25 x ratio; measured afterwards C2 65.4 Hz ... C6 1046.5 Hz.
- **Interpolation slows attacks.** The amp formula ~5 ms into a 10 ms attack: 0.14 at interpolation 40, 0.26 at
  20, 0.31 at 10, 0.48 at 0. (Readings came at the same moment after every note-on, so each is exact, not a
  sample of a spread.)
- **A long burst loses its tail.** A template sent as fast as CoreMIDI takes it lost its last matrix cells and
  macros - two cells one time, three another, a macro a third. Sent 16 messages at a time with 3 ms between, all
  18 cells arrived, twice running. The instrument reported no MidiRxOver task when it happened.
- **cc7 (channel 1 volume) is not in the configuration reply**, so it cannot be read back.
- **Every FormSel is answered with the whole formula** (a Form_Poke stream, ~80 pairs), our own edits included. A
  Release drag that sent FormSel per step drew a reply per step.

## 2026-11-23 - envelopes, again; capture rig

- **Audio**: the Osmose is on QU-24 inputs 3/4 (capture indices 2/3); 28/29 are the mixer output (owner). Captures
  under /Volumes/ext-ssd/Captures/Osmoser; level and brightness over time with the private `envan.py`.
- **An SG at rest outputs its shape's end value.** With the decay as S + (1-S) x ramp down, the amp over a 1 s
  attack rose 0 to 0.16 (the sustain), then jumped to 0.91 when the decay began. Ramp up, made positive, read 1.0
  through the attack.
- **"Pulse at end" is momentary**: a trigger of pulse - 0.5 started the decay SG and stopped it again at once.
- **Neg flags make the next value read as value/100 - 1**: NegW + HeightW 100 gave a zero term; NegW + 0 gave
  -1.00. This also explains the pitch "Below slider" results earlier in the day.
- **Persistence slows every fall, the decay's included**: the filter envelope's last stretch eased off at
  persistence 30.
- **The phase generator ("7 SAWS") sounded nearly sinusoidal** without its OscFilOpt option set (brightness ~300 Hz
  on a 261 Hz note): the reason the filter seemed not to change on that oscillator.
- **The Preset Cookbook**: "There is no generic ADSR envelope control for EaganMatrix"; its Analog ADSR preset uses
  an SG for attack, persistence for decay, and the held note for sustain.
- **Test damage**: selecting and clearing a matrix cell to watch a formula (Row 14, Col 27) left SG4's T cell
  missing and 127 in its F cell. Watching a formula this way must restore the matrix, or the template be re-sent.

## 2026-11-23 - release and decay apart

- **Persistence on the gate, not the envelope**: with release persistence 70 the decay (200 ms to 50%) is now
  unchanged and the release falls smoothly from -54 to -72 dB over 2.5 s, with no retrigger (release2.wav).
- **Sends still drop now and then**: one paced template came back without its four filter-envelope cells; the
  next was complete. Hence the check-and-resend after every template.

## 2026-11-23 - how the Haken Editor talks to the instrument

Read from its Max patch (`_Haken_Editor_.maxpat`, `HE UserPresets.maxpat`):

- **Pacing**: firmware and data files go out one 3-byte message every 1.1 ms ("Short delays replaced by del 1.1");
  flash erases get long waits. Preset files are recordings of the instrument's own output - in 20 factory presets
  most messages have no gap, broken by 2-4 ms pauses, about 1 ms per message on average. Live edits are not paced.
- **Keepalive**: "Editor is Here", ch16 cc116 every second, value alternating 42 / 85.
- **Preset files are confirmed**: the file ends with ArcCnt (cc119) and DInfo 123 (archiveEof); the editor waits
  for Task 5 (archiveOk) before sending the name, and on Task 6 shows "preset download failed; redo". A second
  handshake waits for the name to come back before the next preset.

Tried on the Osmose:

- **Paced at 1.1 ms per message, five templates in a row arrived whole** on the first send (18 cells, every macro).
- **The archive check**: DInfo 121, five controller messages, ArcCnt n, DInfo 123 gave archiveOk for n = 5, 6 and 7
  and archiveFail for 0 and 100 - and **the failure replaced the edit buffer with "Empty"** (no matrix). Too loose
  and too destructive to confirm live edits; not used.

## 2026-11-23 - keys and mono

- **The page follows a preset chosen on the Osmose by itself** (owner) - with the keepalive running, MatOp 125
  arrives and the re-read follows.
- **Osmose keys**: "finger down" comes at the first touch; Z is depth to the aftertouch point; Y is the aftertouch
  below it (User's Guide 9.1). The amp now follows Z squared: 0 / 0.24 / 0.99 for channel pressure 0 / 64 / 127.
- **Mono**: idPoly 1 with idMonoFunc 3 (legato) kept the envelope through a second key; 4 (retrigger) restarted it.

## 2026-12-01 - what existing analogue presets configure

From the Haken Editor folder's preset archives (the 87 written by firmware 8.15 or later carry the matrix, Mat_Poke
and Form_Poke streams in documented form) and the preset description texts:

- **Oscillators**: the usual one is a WaveBank (Bank A or B type 5), not an Osc/Filter bank. Each of its columns is
  one voice with X on it, so unison and detune come built in (a second row, Direct2, adds a per-voice offset);
  BankParam picks saw, square, triangle or LeCaine. Kram's SimpleSynth: square in Bank A and saw in Bank B, both into
  one low-pass Osc/Filter bank.
- **PWM and ladder**: PWM is OscFilTyp 18 (OscFilOpt 0 linear, 1 exponential), its width on the B column; the ladder
  is 19 (0 transistor, 1 diode), fed from the oscillator's row through its input column at 1. Cascades are
  OscFilOpt 1-3 on the plain filters.
- **The VCA is the finger**: the oscillator or filter row goes to SL/SR at Z squared, and the Multiply row times
  SL/SR carries the envelope or release. Every preset uses Z in its formulas as well; the descriptions most often
  give Z as "volume and filter opening", Y as resonance, pulse width or brightness, X as pitch.
- **Summing rows**: Direct1 sets a column, Direct2 and Negative Direct add modulation to it (cutoff, pitch), and the
  Multiply row scales it (vibrato is Multiply x an oscillator's F).
- **Effects**: chorus and delay come from Bank C (SDelay or VDelay), the taps reaching SL/SR through the Audio rows
  switched to taps (RowTyp1); the recirculator is the reverb.
- **Macros i-vi carry the main controls, with names in ConText** ("i=cutoff_cutoff ii=resonance_filterReso ...",
  g1/g2 naming v and vi). The commonest roles over the analogue factory presets: cutoff, envelope amount, release,
  resonance, modulation, envelope time, timbre, vibrato, chorus, decay, delay time, drive, attack, detune, sub.
  Pedal 1 sustain, pedal 2 sostenuto.

## 2026-12-01 - the WaveBank template on the instrument

- **The instrument misses messages right after a source is wired in.** Sending the new template at 1.1 ms a message,
  everything after the cells routing Banks A/B and the noise row into the filter's input was lost - the rest of the
  matrix and the first control pokes - twice running; the ConText and name at the end arrived. A lost cell sent alone
  landed. With pauses after the matrix clear, the bank types and each routing cell the template landed whole once; at
  150 ms the last routing cell was once lost.
- **Three templates back to back left the haken port silent** (no heartbeat) until the owner restarted the Osmose.
- **BankParam defaults to square** (HakenMidi.h defBankParam), so a template must write the wave even for saw.
- The macros i-vi read back as sent (cc12-17 with the low bits in cc86 first).
- **The deaf spell starts a few ms after a routing cell and lasts 300-600 ms**: the noise cell sent 3 ms after Bank
  B's landed once and was lost other times, at 150, 300 and 800 ms pauses alike when it came third. Sent on its own
  afterwards it always landed - hence mending from the read-back instead of re-sending the template.
- **The "clicks" were a step up at every key-up**: +2.2 to +2.9 dB (1/sustain) as the release began, because the
  attack trigger (gate - 0.5) stopped SG1 at key-up and that restarted the decay. With the plain gate as the trigger
  the release is smooth and repeated notes still start from the bottom (captures wavebank/steady2, kgate, repeat).
  The held sustain itself was clean (no residual above -30 dB against the previous period).
- **Channel pressure sent over the haken port is heavily smoothed** (a 0-127 ramp in 30 ms steps rose over ~1 s),
  so pressure steps from the keys cannot be imitated that way.

## 2026-12-01 - vibrato, touch, glide; tempo

- **The deaf spell after a routing cell can pass 800 ms**: one template lost everything sent after the pause (all
  the control values). Values now go before the routing cells.
- **The Multiply row works on WaveBank F columns and on a filter's F column**: vibrato and Y/Z cutoff measured (code-
  notes subtractive.c.md §30, §31).
- **Y can be sent over the haken port as cc74 on the note's channel** (B1 4A vv after 91 ...).
- **Interpolation 100 on a pitch formula is about a 1 s time constant**; 40 is the default.
- **Tempo**: an ancillary value can be the incoming MIDI clock, 1.0 at 120 quarter notes a minute (User's Guide
  9.2, HakenMidi.h aTimeCk 126), and the ancillary operations include divide (aDivide 3). So a delay time of
  k / clock follows the tempo inside the instrument. Not tried yet.

## 2026-12-01 - the delay

- **Every voice runs the delay cells, and the summed delay adds them**: feedback and output came out x polyphony and
  the first test ran away (+5 dB a repeat) until the feedback macro was zeroed. Fixed with ScaleW wDivPoly.
- **Re-sending Bank C's type and TimeSel deafens the instrument for over a second** (the delay memory, shared with
  the WaveBanks, is reallocated): cells sent after it were lost even on the mend. Now 2 s after, and not re-sent.
- **With no MIDI clock the clock ancillary value reads 1.0** (formFloat on the time cell: macro / 1).
- **Clock did not reach the formula** sent on any of the five ports (play, sound engine, din interface, daw control,
  haken), 100 BPM for up to 9 s. The Osmose's global MIDI I/O "ext clock source" decides which input it listens to
  (Preset Cookbook); not yet checked on the instrument.
- The probe's short waits were rounded up to 100 ms (its run loop slice); fixed so a seq of 25 ms waits is a clock.

## 2026-12-01 - key tracking, LFO, reverb

- **A pitch formula without the transpose macro is 4x the key** (the macro carried a /4): key tracking read 8.4 kHz
  for a 2.1 kHz cutoff until the formula's second ancillary became x0.25.
- **aPow works with a macro as the exponent** (key tracking x4.00 over two octaves at m33 = 1).
- **Macros m31-m48 are cc102-119**: m31 is cc102 (a test sent to cc103 moved m32 instead).
- Formulas: 43 of 44 used (V' free).
- **Formulas freed**: K (the plain gate is the matrix's own W), O' and M' (folded into Q' and L'); four free now.

## 2026-12-01 - releases, gains, mono

- **Blend moves a formula's settings, not its output**: persistence blended 10 -> 85 at 0.5 gave a single exponential
  (persistence ~47). A release on a macro costs no formula.
- **Persistence 100 never releases**: notes hung until the macro was lowered. The release top is 95.
- **Pre/Post 63/63 are clean**: +12 dB over 53/52 with the same crest factor; 127/127 saturates hard.
- **The Osmose does not give the EaganMatrix key velocity** (Preset Cookbook: MIDI velocity is for external use);
  Z in Derivative mode (key speed) is the nearest, to be calibrated with real key strikes.

## 2026-12-01 - blocks, and what the instrument loses

- **Formula writes are lost in deaf spells too**, and a cell whose Row message is lost lands on the row before. Both
  are now checked after every template and switch (formulas read back and compared; stray cells cleared).
- **Every matrix write, even a removal, costs the instrument a moment**; cells in a mend go 300 ms apart.
- **The instrument takes seconds to settle after a big rewrite**: a configuration request sent after the whole
  template came back with no cells. Checks wait 4 s.
- **A whole-template rewrite silenced the Osmose for 20 s and more** (owner); a block switch that changes only
  what differs, about 1.5 s.
- **The mod slider is pedal 2** (Preset Cookbook), its controller the Pedal2 setting - cc13 (macro ii) by default.
- **Pre 52 / Post 127** is about -18 dB on the owner's DAW and clean.

## 2026-12-01 - dropped notes and DSP

- **Notes dropped in POLY were memory, not CPU**: the delay's 1.6 s memory starved the WaveBank voices; at 800 ms 8
  voices are whole. Polyphony expansion lost notes too and is now off.
- **UsgDisp = 32 x DSP + usage in 4% units** (HakenMidi.h cc_txUsg_rxDis). DSP 1 holds the voices (~10-12% each
  here), DSP 3 the shared effects (recirculator ~8%). Table in code-notes subtractive.c.md §52.
- **The Osmose gives the EaganMatrix no key velocity**; loudness follows key depth (Z), so pressing faster reaches
  depth sooner - the owner's "velocity". A true strike value (Z derivative held for the note) needs calibrating
  with real key strikes.

## 2026-12-01 - key speed, measured with the owner playing

A formula of Z in Derivative mode (key speed), persistence 90, watched with formFloat while the owner played soft,
medium and hard notes: held peaks soft 0.02-0.05, medium 0.04-0.06, hard 0.87-1.0 (capped at the formula's 1.0) -
about 40:1, so a strike velocity would need a logarithmic law. Releasing the key reads negative (-0.06 to -0.19).
Persistence does not reset per note (a hard strike took 20 s and more to fade), so the value would have to be
sampled once per note: an SG reading with a SampleAndHold shape samples a formula when its SG triggers (User's
Guide 7.4) - the attack SG at note start. Owner: with the voice loss fixed, depth-driven loudness is good enough;
a sensitivity control first (built, §53). Strike velocity is parked.

## 2026-12-01 - mod slider, overload warnings

- **The mod slider is pedal 2**, routed by s_Mat_Poke Pedal2 - but only to the 7-bit controllers: cc43 (a 14-bit
  macro's coarse byte) did nothing, cc17 (macro vi) works (multiplier 1.08 -> 2.00 measured). The Osmose's own MIDI
  output carries the slider as cc1 meanwhile (owner).
- **"Reduce Polyphony" is Task 10** (ch16 cc109 10). The Osmose sent it 67 times in 10 s with a ladder filter at 4
  voices while UsgDisp said DSP 1 60% - the heartbeat is no overload detector.

## 2026-12-01 - clicks on note start

- **The click is the amp stepping at 1 kHz.** Notes played over MIDI with pressure (osmose_probe seq, D1 7F) and
  captured on QU-24 3/4 (wavebank/clk_onsets.wav): every onset carries a burst above 5 kHz about 38 dB under the
  note's peak for 6-8 ms, then 40 dB lower. Its spikes sit on an exact 1 ms grid from the onset (1.00, 2.00, 4.00,
  5.00 ms), 17 dB above the folded average - a control-rate gain applied in steps while the level climbs in about
  5 ms. The release and sustain show the same grid much weaker. A slower attack makes each step smaller, which is
  why only an impractically long one hides it (owner).
- **Not the filter envelope**: Env Amt (macro iii) was 0 in that patch, and the burst is far shorter than any decay.
- **Macro vi did most of the cutoff there** (Mod To CUTOFF, cutoff dial at 16): with vi at 0 the note fell from
  0.19 to 0.003 peak.
- **A MIDI note with no pressure is silent** in the template (level follows key depth): send channel pressure too.
- **Fixed by interpolation on the amplifier formula** (N, formula 15 in that layout): 0 gave a -59/-60 dB burst,
  3/6/12 gave -76..-89, and 4 with nothing else playing -79..-94 (clk_interp_*.wav). The attack still reaches
  full level within a few ms.
- **Post 127 distorts with high resonance** (owner): the default is now 100.

## Upload timing (2026-12-03)

Timed with `OSMOSER_TIMING=1 OSMOSER_AUTOSEND=1 OSMOSER_PORT="Osmose 49 haken"` (transfer.c notes §5), one whole
template upload, layout 23:

| Stage | Time |
|---|---|
| Layout, 3282 messages at 1.1 ms, then the 4 s settle (`CHECK_PAUSE_MS`) | 0 - 5.8 s |
| The read-back shows **0 matrix cells** (layout has 26): round 2 sends "what is missing", 220 messages, every cell paced 300 ms (`MEND_CELL_PAUSE_MS`) plus the bank pause | 5.8 - 8.9 s |
| Another reply (not round 2's own request) shows the layout **is** in; the values are scheduled behind round 2's pauses still in the queue | 8.9 - 25.9 s, 17 s waiting |
| Values (94 messages) and the 37 formulas checked | 25.9 - 28.3 s |

Total 28.3 s. Reading: the first read-back is a false negative - the instrument answers before it has settled,
with an empty matrix, though the layout had landed - and the needless mend then holds up the values for 17 s.
Ideas, in order of payoff:
1. A read-back with an EMPTY matrix while a template is landing: ask again after a short wait rather than mend.
2. When the layout is found in, drop what is still queued for the mend (CoreMIDI `MIDIFlushOutput` on the
   destination, with hakenMidi's sent/scheduled counts brought into line) so the values go at once.
3. Then the 4 s settle itself: poll with requests instead of one fixed wait.

A second run gave the same pattern at 30.8 s. **Idea 1 built** (graphics.c notes §10a: an empty matrix while a
template is being checked is asked for again after 1.5 s, `EMPTY_REASK_MS`, instead of mended): the re-ask found
the layout in, no mend was sent, and the whole upload took **18.7 s** (layout 0 - 5.8 s, re-ask and settle to
8.95 s, the values' own 5 s wait to 13.8 s, values and 37 formulas checked by 18.7 s). Ideas 2 and 3 are still
open; the remaining 5 s before the values is the deaf spell after routing cells, so idea 3 (polling) is the next
saving.

**Why the read-back was "false"** (same day): it was never the answer to Osmoser's check. The instrument sends
its configuration by itself during a template - once just after the clear (empty matrix, about 5.8 s) and again
once the last routing cells land (about 8.9 s) - while Osmoser's own request still waited behind the layout and the
4 s settle. The same queueing made the pop-up read "0 of N" for whole stages: their messages were scheduled behind
earlier ones. Fixed (graphics.c notes §10b, §16 addendum; hakenMidi.c notes §12): a "not ours" configuration
arriving before the check has gone is ignored; one showing the template whole is taken when it comes and
everything still queued is flushed, so the values go at once; a queued stage reads "Waiting for K earlier messages
to go". Two runs: **11.1 s** each, no mend, and the value check (graphics.c notes §17: a read-back 3 s later) found
0 of 83 controls differing - nothing lost by sending the values straight after the routing cells. Down from about
30 s. What is left is the layout itself: two 2 s bank pauses and 3282 messages at 1.1 ms.

`BANK_PAUSE_MS` 2000 -> 500 (one run, same day): **8.1 s**, layout in at the first check, value check 0 of 83
differing. One run only - if a bank type change is ever lost, put it back. The way to go further is to wait for
an answer rather than a time: the clear is already answered by the instrument's own configuration report, and a
configuration request re-asked every few hundred ms is answered only once the instrument listens again (timeout,
three tries, then the old fixed wait).

## 2026-12-08 - The Osmose's lateral bend (from the published guides)

- The key's sideways bend range is the Osmose's own setting, Sensitivity > Bending (none, 1/4 st ... 96 st; Osmose
  Preset Cookbook, sound engine menus), not part of the EaganMatrix preset. The Overlay Developer's Guide says rounding
  "should not be used with Osmose which sets key bend range on the Osmose". Nothing in HakenMidi.h sets it.
- A formula's X carries the key's pitch and the bend as one value (User Guide, X formula: nn includes the finger's
  offset), so Osmoser's pitch formula cannot scale the bend apart from the key.
- X Quant (quantise X to Q half steps) on the pitch formula snaps the bend away only while Bending is 1/2 st or less;
  with 1 st, a push right jumps a semitone (User Guide §9.4: "for true key rounding on Osmose, set bend=off").
- So a 0 to +-2 st dial needs the Expressive E side's own protocol (todo: "Find how the Expressive E side ...").
- External MIDI: the Osmose has a "Poly aftertouch" playing mode, and its Pressure (key depth) and Aftertouch can
  each be assigned to ch. press, poly at, bend or a cc - the key's depth as poly pressure, without MPE.


## 2026-12-18 - the HAKEN pages on the instrument

On "abyss lands", firmware 10.52, from the new MATRIX page:

- **The configuration reply carries the whole matrix**, decimal constants as MatDecHi/Lo before MatVal 49 (.50,
  .10, .01, .90, .70, .60, .30 in this preset) and muted cells with bit 64 set in MatVal. Read and drawn correctly.
- **Writes read back as sent**: a decimal .1234 (MatDecHi 12, MatDecLo 34, MatVal 49) into an empty cell, MatOp 122
  to mute it (back as 49 + 64), MatVal 0 to clear it; a formula's W height by one s_Form_Poke pair (with its Neg
  flag) and back. Each checked by a configuration or formula request straight after.
- **The Thumbnail stream lists all 44 formulas** here, used or not - so it does not say which formulas exist.

## 2026-12-18 - reading formulas: rate, and what an unused one holds

On "abyss lands" (22 formulas in the matrix), `OSMOSER_TIMING=1` on the HAKEN page:

| Requests out at once | Time for all 44 | Content |
|---|---|---|
| 1 | 4.43 s | the same checksum every run |
| 2, 4, 6, 8 | 2.52 s | same |
| 16, 44 | 2.50 s (with a 6 s timeout) | same |

- **The instrument answers about one formula every 57 ms** (a Form_Poke stream of about 80 messages), whatever is
  queued: every request is kept and answered in order. One at a time adds a round trip each. (With a 0.6 s timeout
  the 16- and 44-deep runs looked as if requests were lost; they were only late.)
- **A formula the matrix does not use is a fresh formula**: all 22 unused (A'..V') matched `kFormulaBase` in every
  id. The 22 in use differed from it in 2 to 17 of 79 ids, about 9 on average.
- Reading only the formulas the matrix uses: **1.27 s**, from 4.43 s.

## 2026-12-18 - clearing the matrix keeps the formulas; partial formula writes

- **MatOp 125 (clear) empties the matrix and nothing else.** Formula A, changed by a Form_Poke to 41=20 42=60,
  read back the same after the clear; the configuration reply afterwards had no matrix cells. So a template cannot
  send its formulas as differences from a fresh one. (HakenMidi.h's archive retrieval, ccDInfo cfRetrieveArch,
  would reset to defaults, but stays in that state until curGloToFlash, a flash write - not tried.)
- **A Form_Poke stream with only some ids changes only those.** A block switch on our verified layout now sends
  each changed formula's changed ids: osc 2 -> osc 2 + unison + LFO wrote 636 ids where whole formulas were 790
  (810 messages, 2.1 s), every formula read back as written. Most of what is left is the 8 formulas new to the
  layout, which the instrument holds in an unknown state and so go whole.
- The value check after that switch reported Polyphony sent 0.400 / holds 0.500 and Filter 2 Type and Slope off,
  the same with whole formulas. Two bugs, both fixed (subtractive.c notes §63): Voices defaulted to 0.4, not one
  of its steps; and the read-back took a switched-off block's type (Filter 2, Osc 2, Osc 3) from whatever an
  earlier sound had left on the instrument. After the fix: 0 of 83 differ, both for that switch and for switching
  Osc 3 and Filter 2 off (which sends no formulas: 127 messages).

## 2026-12-18 - the FM template on the instrument

- **The template code was shared out first** (`templateParts.c`, `template.h`): the subtractive template send was
  recorded with `OSMOSER_DUMP_SENDS` before and after, matrix cleared each time - byte for byte the same, the only
  difference a keepalive at the end. The same again after `graphics.c` went through the template interface.
- **The FM template went in first time**: 30 formulas, 2656 messages, 7.5 s; every formula read back as written,
  0 of 42 controls differ. A cold start reads "Osmoser FM" and recognises the layout from m48 (0x1000 + algorithm).
- **An algorithm switch** (5 -> 1) rewrote the four level formulas (316 ids) and mended the cells: 398 messages,
  4.0 s, all 30 formulas as written, 0 of 42 differ, and a cold start shows 4>3>2>1.
- Not heard yet: the edit buffer was left holding it for the owner.

## 2026-12-18 - the FM template measured

Notes played over the haken port with pressure (ch 2, D1 7F) and captured on QU-24 3/4, under
/Volumes/ext-ssd/Captures/Osmoser/fm; macros set straight over MIDI between notes.

- **Pitch exact**: ratio 1 plays 523.22 Hz on C (as the subtractive template), ratio 4 2092.90 Hz.
- **The In column is phase modulation, 1.0 = 2 pi rad** (User's Guide): carrier ratio 4, modulator 1, Index 0.02 /
  0.05 / 0.1 gave first sidebands at -24.4 / -16.3 / -10.0 dB; Bessel J1/J0 at 2 pi x Index: -24.0 / -16.0 / -9.6.
  At 1:1 the lower sidebands fold onto the harmonics and the result depends on the modulator's phase, so a plain
  sine-PM fit there is meaningless - use a ratio whose sidebands stand apart.
- **A DSF with a cell in its S column is never a pure sine**: S = 0 (formFloat -7.6e-37) still plays harmonics
  26.1, 52.2 dB down, whatever the level (not the output stage); a negative S changes nothing; clearing the cell
  gives a pure sine. Bright now adds and clears the cell (fm.c notes §9).
- **Feedback**: operator 4 on itself is clean up to 0.175 of a cycle, a light hash 26 dB down at 0.2, mostly noise
  by 0.225 (harmonic-to-noise -12 dB). Full scale was half a cycle (the top half of the dial was noise); now 0.2.
- **Four carriers at full**, in phase, peak at -15.3 dBFS against -27.2 for one: the 1 / count heights add up to
  one carrier at full, no clipping.
- **Mod envelope** with Env Amount 1, Index 0.1, sustain 0.3: sidebands from about -11 dB at the onset to -20.5 dB
  by 0.25 s (predicted -20.5), held, then falling on release.
- A template send once needed its mend round: 17 of 18 cells at the check (a routing cell lost in the deaf spell,
  subtractive.c notes §27); mended, then checked clean.
- A trap for the capture helper: an empty argument passed to `osmose_probe seq` ("400" read as the bytes) sent no
  note at all, and the capture was the noise floor - not the Osmose going quiet.

## 2026-12-18 - stability and comms pass

All on the Osmose, edit buffer only, sends spaced at least 6 s apart and each from a cleared matrix.

- **The instrument clears its own matrix announcement mid-send.** During a template send it sometimes sends All
  Sound Off on channels 1-4, then MatOp 125 and 119, by itself (twice in one FM send, not in another), apparently
  rebuilding its voices after the bank or oscillator types change. Our own clear is not echoed. So MatOp 125 does
  NOT reliably mean "the player chose a preset": a rule that let a send go on that announcement stopped a good send
  at 3.2 s, and was taken out again (graphics.c notes §23).
- **Letting go of a send** (graphics.c notes §23): the instrument going away, a reply that never comes, formulas
  that never come back and a layout that will not land all end the send the same way: everything still queued is
  dropped from CoreMIDI and every check forgotten. Tested by announcing a preset change 2 s into a send: nothing
  more went out.
- **The panel is live during the formula check** (graphics.c notes §18). An edit and an algorithm switch made then
  both landed: the switch waited for the check (it is a layout change) and then ran, 3.0-3.7 s, and the value
  check was clean (0 of 42). A configuration the instrument sends during our send no longer reads values back into
  the panel: the first try took the algorithm back from one, so the waiting switch went out as no change at all.
- **Message pace 0.8 ms, from 1.1** (hakenMidi.c notes §3): three FM at 0.8, three at 0.6 and three subtractive
  at 0.8 all landed whole at the first check, every formula as written, values clean. 0.6 saved only another 0.1 s.
- **No pause after the clear, 100 ms after FM's types** (subtractive.c notes §27, fm.c notes §7): three
  subtractive and three FM sent alternately (so the types changed every time), and three FM over FM, all whole at
  the first check.
- **Send times**: subtractive 8.1 -> 6.6 s, FM 7.5 -> 5.5 s, an FM algorithm switch about 3.7 s. A subtractive block
  switch still takes about 10 s: it waits the full 5 s settle after the routing cells before reading back.
- **Filter 2's Routing read back wrong while Filter 2 was off**: the value check said control 70 sent 1, holds 0.
  The layout clears the series bit with Filter 2 off, and the read-back turned SERIES into PARALLEL. Fixed
  (subtractive.c notes §63).
- **The MIDI reader took a status byte as data.** A clock or active-sensing byte inside a message made, for
  instance, controller 248 on channel 1, written past `ch1[128]`. A fuzz harness (scratchpad, not in the repo)
  feeding a real configuration reply in random packet sizes with real-time bytes sprinkled in broke the old reader
  in every one of 50 runs (1238 writes out of range); the new one (hakenMidi.c notes §15) parsed all 50 to the
  clean reply's preset, and random bytes and Haken-shaped streams ran clean under AddressSanitizer and UBSan.
- **A user-names reply published 128 false presets.** Task 32 is answered with a Name stream per slot ("-" for an
  empty one) between Task 54 and 55, then a full configuration; every Name was taken as a configuration's end. Now
  a Name ends a reply only after a MatOp 126 has opened one (hakenMidi.c notes §16): the same reply fed through
  the reader publishes one configuration, "Osmoser FM".

## 2026-12-18 - the drum template

A DRUM tab (`src/drum.c`, `code-notes/drum.c.md`): a 16-mode BiqBank in bank A struck by low-passed noise from
Osc/Filter bank 1, which is also mixed in as a noise layer, with a pitch sweep at the strike. It landed at the first
send: 18 formulas as written, 3.7 s, value check 0 of 21. What the captures (`/Volumes/ext-ssd/Captures/Osmoser/drum/`)
found and fixed:

- **Single-cycle SGs triggered by W fire again at note-off** on the Osmose: every release struck the drum a second
  time (with the noise layer up, a burst as loud as the first). With the trigger cell emptied there was none. The
  envelopes are now dual SGs, which trigger on the touch alone (§7). Not seen on the subtractive and FM templates,
  whose envelopes are gated, so a release retrigger there is masked - worth a look.
- **An Osc/Filter filter with no B column self-oscillates**: B 0 is full resonance. The "noise" was a 919 Hz tone with
  harmonics and the cutoff did nothing until a constant 1 went into the B column (§8).
- **BiqBank decay**: T60 = 2.7 s x 10^(-5 (B - 0.5)) at 262 Hz, so below B 0.4 the modes ring for tens of seconds and
  All Sound Off does not stop them. The first Decay range (B 0.005-2) rang on and on; it is now a time, 20 ms to 8 s (§5).
- **The column properties** behave as the Guide says (§6): sF spaces mode n at F (1 + sF (n - 1)), qF adds
  (n - 1)^2 qF F, sA darkens (3 leaves the fundamental alone), sB damps the upper modes (past 0.3 only the
  fundamental). The first Ring default (sB 0.7) left one partial; Ring now spans sB 0-0.3.
- A trap in the measuring, not the instrument: `osmose_probe seq` takes strict (bytes, ms) pairs, so two delays in
  a row shifted every later group and the notes never went out - a run of "silent" captures.

