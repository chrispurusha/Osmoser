# hakenMidi.c notes

## 1. `message()`

Only what the header line needs is decoded: hardware (CVCHi), firmware (VersHi/VersLo) and the Name stream.
Stream bytes arrive two per ch16 poly pressure message (one per channel pressure on firmware 10.09 and earlier).

## 2. `haken_midi_connect()`

The Osmose has five ports and only "Osmose 49 haken" speaks the protocol, so the default search is for "haken",
then names a Continuum or EaganMatrix Module might use. Connecting asks for the configuration (Task 16) so the
header fills in.

## 3. `haken_midi_send()`

One 3-byte message every 1.1 ms - the Haken Editor's own pace for firmware and data files - given as CoreMIDI
time stamps, so the call returns at once and CoreMIDI delivers them on time; anything sent meanwhile is stamped
after the queue, so order holds. A template (~1,900 messages) takes about 2 s. Sent faster (16 messages every
3 ms), a template now and then lost its tail; at this pace five in a row arrived whole (findings 2026-11-23).

Since 2026-12-18 one message every 0.8 ms. Evenly paced, faster than the Haken Editor's 1.1 ms: three FM templates
at 0.8 ms, three at 0.6 and three subtractive at 0.8 all landed whole at the first check, every formula as written
and the value check clean; the subtractive send went from 8.1 to 7.1 s and the FM from 7.5 to 6.2. 0.6 bought only
0.1 s more (the rest is pauses and the formula check), so 0.8 keeps the margin. `OSMOSER_SEND_GAP_MS=<ms>` sets
another (0.2 at least) for testing - 1.1 if a template is ever seen losing its tail again. The earlier loss was in
bursts (16 at once), not even pacing.

## 4. `tHakenPreset`

The edit buffer as the replies describe it. A configuration reply is collected into a private copy - the matrix
between MatOp 126 and 119, the s_Mat_Poke stream, channel 1 controllers and macros - and published when its Name
stream ends (the last thing in the reply), with its serial raised. Formula replies (FormSel n, then a Form_Poke
stream) are published as they end, each raising the formula serial.

## 5. Formula replies

A Form_Poke stream belongs to the formula the instrument last named with FormSel, which it sends just before.

## 6. Macros

Each macro's low 7 bits come first: cc86 for i..vi and m7..m48, cc97 for m49..m90. The configuration reply sends
both sets on the same controller numbers, so a value after cc97 is not taken for m7..m48.

## 7. A new preset

The instrument sends ccMatOp 125 (matClear) "to Editor at new preset load" (HakenMidi.h); seeing it sets a flag
the loop turns into a configuration request, so the page follows a preset chosen on the Osmose.

## 8. Keepalive

The Haken Editor sends ch16 cc116 (ccEditor, "Editor is out there") every second with the value alternating 42
and 85 ("any data value ok"); stopping it makes the instrument lose the editor and restarting it forces a resync.
Osmoser does the same.

## 9. `haken_midi_pause()`

Moves the next send's timestamp on, so whatever is sent next waits that long after the last message scheduled.
For the instrument's deaf spells after a rewiring (subtractive.c notes §27).

## 10. How busy the instrument is

The heartbeat reports each DSP's load in one controller: `32 x DSP + usage`, the usage in units of 4%. Kept per DSP, 1 to 3
(0 is not reported). A "Reduce Polyphony" task message is kept as the time it came, so the panel can show it for a while.

## 11. Counting what has gone out

Every send is scheduled by time stamp (§3), so `haken_midi_send()` returns long before its messages leave. Each
send is recorded as a segment - its first message's time, its size and the count before it - in a ring of 1024, and
`haken_midi_sent()` counts the messages whose time has come: within the newest segment that has started, one
message per SEND_GAP_MS. Pauses (§9) fall between segments, so they hold the count rather than skew it. Everything
older than the ring has gone. `haken_midi_queue_seconds()` is the time until the last scheduled message (or the end
of a pause) is due. Both are called only from the UI thread, which is also the only one that sends.

## 12. `haken_midi_flush()`

Drops every message still waiting for its time stamp (CoreMIDI's `MIDIFlushOutput` on the destination) and brings
the counts into line: what had gone by then is both the sent and the scheduled count, and the next send starts now.
Used when a check finds the template already in while a mend or a settling pause is still queued (graphics.c notes
§10b). A flush can cut a matrix cell between its Row, Column and Value messages; that is harmless, since every cell
sends its own Row and Column again.

## 13. The rest of the configuration reply (2026-12-18, for the HAKEN pages)

- **Decimal constants**: a cell holding .0001 .. .9999 arrives as MatDecHi (the first two digits), MatDecLo (the
  last two, left out when 00), then MatVal 49. The digits are kept beside the cell as 0..9999; the instrument has no
  constant with a whole and a fractional part.
- **Muted cells** arrive with bit 64 set in MatVal (HakenMidi.h matDisBit), kept in the cell as is.
- **Streams** kept for the editor: ConText (text), the three graphs and the two pitch-trim lists, Kinetic, BiqSin
  and Conv (raw bytes, up to 48), and the Thumbnail stream - four bytes per formula: its number, its lowest macro
  (127 none), its SG or delay tap and operator, and dimming bits - which tells which formulas exist without asking
  for each.

## 14. `OSMOSER_DUMP_SENDS` (a test aid)

`OSMOSER_DUMP_SENDS=<path>` writes every message handed to `haken_midi_send()` (three hex bytes a line) and every
pause to a file, so the bytes two builds send for the same action can be compared - how the move of the shared
formula builders into templateParts.c was checked to change nothing (2026-12-18).

## 15. `parse_bytes()`

The bytes are read as MIDI defines them: a real-time byte (0xF8-0xFF: clock, active sensing) can fall anywhere,
even inside another message, and is skipped; a status byte ends whatever message it interrupts; SysEx and the other
system messages are skipped and cancel running status; a message may run on into the next packet. The reader before
2026-12-18 took the next two bytes as a message's data whatever they were, so a clock byte inside a channel 1
controller became controller 248 and wrote past `ch1[128]`. A fuzz harness (private, scratchpad) showed it on the
first try: a real configuration reply re-cut into random packets with clock and active-sensing bytes sprinkled in
broke the old reader at once, while the new one parsed all 50 re-cut copies to the same preset as the clean reply,
and random bytes and Haken-shaped streams under AddressSanitizer and UBSan ran clean.

## 16. Which Name ends a configuration

A configuration reply opens with MatOp 126 and closes with the Name stream (§4). A user-names request (Task 32) is
answered with Task 54, one Name stream per slot (128, "-" for an empty one), Task 55 - and then a full configuration.
Taking every Name as the end of a reply published 128 false presets, named "-". A Name now ends a reply only after a
MatOp 126 has opened one; the instrument's own reports open with it too (three monitored, 2026-12-18).


## 17. Windows

The Windows build (Docs/windows.md) replaces CoreMIDI with winmm, under `#if defined (_WIN32)`; the Mac compiles
exactly what it did. What each piece stands in for:

- **Ports by name.** `midiInGetDevCaps` / `midiOutGetDevCaps` names, matched without case. Windows' own USB MIDI
  driver names a device's second and later ports "MIDIIN2 (name)" one way and "MIDIOUT2 (name)" the other, so
  the direction word is taken off before an input is matched to an output - "MIDIIN5 (Osmose 49)" becomes
  "5 (Osmose 49)", keeping the number, without which ports 2 to 5 would all match port 2. A whole name is tried
  before a part of one - otherwise "Osmose 49" (port 1) would also match port 2's. The Osmose's haken port is
  not named there (2026-12-19, Windows 11, firmware 10.52): its five ports show as "Osmose 49" and
  "MIDIIN2..5 (Osmose 49)", and only the fifth answers a configuration request, so "5 (Osmose" is the last of
  the names tried at start.
- **Input.** A `CALLBACK_FUNCTION` gets each short message whole (`MIM_DATA`) and hands it to `parse_bytes()`
  (§15), then counts and wakes the panel as `read_proc()` does. SysEx is not asked for: Osmoser uses none.
- **Timed output.** winmm has no time stamps, so each message is queued with the time CoreMIDI would have been given
  (the same 0.8 ms pace, §3) and a thread sends whatever is due, waking every millisecond (`timeBeginPeriod(1)`).
  At 0.8 ms a wake sends one or two; the order and the average pace are the Mac's. `haken_midi_flush()` empties the
  queue, as `MIDIFlushOutput` does. The counts and times (§11) are the Mac's code, on `QueryPerformanceCounter`.
- **One program per port.** A winmm port opened by one program cannot be opened by another, so the Haken Editor
  and Osmoser cannot share the instrument at all, even for a moment.


## 18. Linux

The Linux build replaces CoreMIDI with the ALSA sequencer, under `#elif defined (__linux__)`; the Mac and Windows
compile exactly what they did (checked by preprocessing for each, 2026-12-19). It follows the Windows version (§17):

- **Two sequencer clients**, both named "Osmoser": one reads, on a thread of its own blocked in
  `snd_seq_event_input()`, and one sends, on the sender thread. ALSA does not promise that one client may be read
  by one thread while another writes to it, so each thread has its own.
- **Ports by name.** Every port another program can be connected to, named "Client:Port" (or the port's name
  alone when it already begins with the client's), matched without case, a whole name before a part of one, as on
  Windows. The System client and Osmoser's own are left out; "Midi Through" stays, a loopback for testing.
  NOT YET CHECKED with an instrument: whether the Osmose's haken port is named on Linux, or needs a fifth-port
  default as on Windows.
- **Input.** Each event from the connected source is turned back into bytes (`snd_midi_event_decode()`, running
  status off) and handed to `parse_bytes()` (§15), then counted and the panel woken, as `read_proc()` does.
- **Timed output.** As on Windows: a queue stamped with the time CoreMIDI would have been given, and a thread that
  sends what is due. It wakes every quarter millisecond rather than every millisecond, since Linux sleeps that
  finely; through Midi Through 200 messages took 160.0 ms, the 0.8 ms pace exactly. The clock is CLOCK_MONOTONIC
  in nanoseconds, under the Mac's name `mach_absolute_time()`, so the counts and times (§11) are the Mac's code.
- **Sharing.** Unlike winmm, ALSA lets the Haken Editor (under Wine, say) and Osmoser be connected to the
  instrument together, as on the Mac.

## 19. `haken_midi_port_present()`

Whether the connected port is still listed: by its endpoint on the Mac, by its name on Windows and Linux. Asked once
a second (graphics.c notes §24).

## 20. `haken_midi_silent_seconds()`

How long nothing has been played, for what would be heard if it were sent during a note. The haken port repeats every note,
those sent to it included. Keys down, the sustain pedal, a configuration being read and any pressure count as playing.
An All Sound Off lifts every key whichever channel it names: after a layout change the instrument sends it on channels
1-4 only, then starts a held note again on another channel, and never ends the old one. A key silent for 30 s is taken as
lost. An instrument that repeated no notes would seem silent always, which is how it was before.

## 21. Live values (2027-01-01)

Channel 1 controls, the grid and the property streams are kept in `gPreset` as they arrive, whether they belong to a
configuration reply or came because a knob was turned, and `liveSerial` counts them. The ConText stream is the first of a
reply, so the properties of the sound before are cleared there: a stream left out means it is not used.

## 22. The preset lists (2027-01-01)

Task 32 lists the user's 128 slots between tasks 54 and 55, task 39 the instrument's own between 49 and 40. Each preset is a
Name stream, a ConText stream, BankH, BankL and a program change, which ends it. An empty slot is called "-". One of the
instrument's presets may come once under each of its categories; only the first is kept. A matrix dump beginning in the
middle means the end of the list was lost.

## 23. `s_Float` (2027-01-01)

A 32-bit float, six bits to a byte from the lowest. `haken_midi_watched()` also says how old it is.
