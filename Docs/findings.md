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
