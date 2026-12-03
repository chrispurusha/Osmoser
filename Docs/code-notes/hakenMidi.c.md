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
