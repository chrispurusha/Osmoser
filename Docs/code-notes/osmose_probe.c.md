# osmose_probe.c notes

The longer comments for `tools/osmose_probe.c`; the code points at each as `// notes §k`.

## 1. `decode_message()`

Channel 16 poly pressure carries two stream bytes (firmware after 10.09); channel 16 channel pressure carries one
(10.09 and earlier, and the older preset files). Both are appended to the open stream, which cc56 opened and
cc56 127, or the next cc56, closes. Any other message closes a stream too, so a stream cut short still prints.

## 2. `find_endpoint()`

The Osmose has five ports and only "Osmose 49 haken" speaks the Haken protocol, so the default search is for
"haken" first, then names a Continuum or EaganMatrix Module might use. A plain "Osmose" match would take the play
port, which is listed first. `-p` overrides.

## 3. `is_heartbeat()`

The instrument sends a status group about once a second (findings 2026-11-23): ch16 cc82, cc111, cc114, cc118 and
ch1 cc82. A request's reply is over 1.5 s after the last message that is not one of these; counting them, the probe
always ran to its timeout.

## 4. The Float stream (10)

HakenMidi.h s_Float: a 32-bit IEEE float in six sData of 6 bits each, least significant first, with a "finger
down" bit just above the float. It is what MatOp 108 (formFloat) streams for the selected formula, and 106
(colFloat) for a matrix column: a way to watch a formula's value while a note plays.

## 5. `seq`

Sends each quoted group of bytes, then listens for the number of milliseconds after it, all on one connection, so
a note can be played and a formula watched in one run.
