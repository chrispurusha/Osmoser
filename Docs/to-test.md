# Osmoser - to test

Finished code that is built but not yet checked against the instrument. Confirmed: delete the line. Failed: move it
to `todo.md`.

- `osmose_probe monitor` while playing and turning the Osmose's knobs: which messages arrive on the haken port
- Play across the keyboard: both oscillators at concert pitch everywhere; Octave and Semi as marked
- WaveBank template (2026-12-01) by ear: each Wave, PW on SQUARE, Voices 1-5 with Detune, Osc 1/2 and Noise levels, every filter Type and Slope, the two ladders, Cutoff 20 Hz-10 kHz and Resonance
- The template is recognised after one send and one mend (log: "sending what is missing" at most once)
- No clicks by hand: note-off (fixed 12-01), fast repeated notes, chords past 4 voices (voice stealing at polyphony 4), pressure changes while holding (the gate formula has interpolation 0)
- The Osmose's own knobs i-vi move Cutoff, Resonance, Env Amt, Detune, Osc 1, Osc 2; does the Osmose show the ConText names; does the panel follow a knob turn
- Voices down (e.g. 3 to 1) live: the cleared cells go and the layout is still recognised
- Filter envelope after the macro change (amount on iii, sustain on m19): same sound as before
- Choose another preset on the Osmose with Osmoser in front: with the keepalive running, does the page grey by itself (MatOp 125 announced), or only when the window comes back to the front?
- Store the template to a slot under another name, choose it again: recognised, and the panel shows its values
- Zipper noise when moving Sustain or Amount quickly (the envelope formulas run with interpolation 0)
- Attack at 10 ms sounds like 10 ms now (interpolation was adding about as much again); longer attacks ramp rather than jump
- Instrument > Port and Find Instrument; the header with the Osmose off, on, and with the Haken Editor holding the port
- GLOBAL: Pre, Post and Reverb by ear; find their laws (dB?) for value text
- ENV by ear (measured correct, not yet heard): attack ramps, decay to sustain, the filter envelope with Amount up; Release times against the dial
- Release dials by hand: smooth, no flicker, the sound following within 40 ms
- Key depth at 100%: light touches and stage vibration near-silent; does it feel right, or should the curve or the default change?
- GLOBAL Volume (cc7) and FILTER Env Amt by hand
- MONO by hand: LEGATO, RETRIG, RETRIG LIFT with real keys
- MOD page by hand: vibrato Rate/Depth and Aftertouch with real keys; Y and Key Depth on the cutoff; does the 3x (two octaves) range feel right
- Glide by hand in MONO LEGATO and POLY: is 0..100% (interpolation 40..100) a useful range, or should the top be lower
- FX DELAY by hand: Time, Feedback (no runaway at 100%: 0.95 / polyphony per voice), Mix; with POLY and MONO (wDivPoly with polyphony 1)
- Delay Sync with clock: check the Osmose's Global > MIDI I/O "ext clock source", send clock from the DAW to that port, and watch the delay follow the tempo
- MOD LFO by hand: Shape SINE/SQUARE, Cutoff and PW amounts (PW only audible on SQUARE), Key Track 0-100% across the keyboard
- FX REVERB by hand: SHORT/LONG, each dial, Mix; the old preset's reverb settings are read back rather than reset
- Pressure changes while holding (gate interpolation 4): smoother, and attacks still sharp
- Release on the Osmose's knob iv: dial and knob agree, times as shown; filter release dial
- ENV Curve LINEAR/GENTLE/STEEP on both envelopes by ear
- GLOBAL Voices 2-12 (DSP: does the instrument cut polyphony with the ladder or 5 unison voices?), MONO Priority LAST/LOUDEST
- Pre/Post 63 by ear with big chords and 5 unison voices: no crunch
- Block On buttons by hand: each switch is short (about 1.5 s of silence), the panel stays lit, the "off" controls read "off"
- OSC 3 by ear: DSF / INT DSF / PWM, Shape (PWM width), Octave, Semi, level; DSP load with PWM
- FILTER 2 by ear: SERIES and PARALLEL, types, the Cutoff offset; with two ladders, polyphony
- Mod slider: cutoff up to about +1.6 octaves with CUTOFF MOD on, nothing to the resonance
- Delay Mix 0 really silent after a template (values now re-sent from the panel)
- Pre 52 / Post 100 with big chords, 5 unison voices and high resonance: no crunch, level still near -18 dB on the DAW
- POLY repeated notes on one key with real keys (fixed: delay memory 800 ms, expansion off); Voices 6 and 8 with every block on - watch the header's DSP readout
- Reverb On/Off and Delay On/Off (both off by default now)
- ENV KEY DEPTH Sensitivity and Curve by hand: lighter touch reaching full level; HARD louder early
- FILTER Slope 6-48 dB on LP/HP (6 and 18 dB are the 1-pole filters) and the ladders' "24 fixed"; OSC Fine on all three
- Mod slider and knob vi move the cutoff up to an octave (CUTOFF MOD on); Osc 2 level from the panel only now
- LFO rate default 6.03 Hz on a fresh template; header "REDUCE POLYPHONY" when the Osmose asks
- Mod To CUTOFF: slider opens the filter fully (about x10); Mod To ENV AMT: slider scales the filter envelope, Env Amt still works
- OSC Stack 2+ with UNISON off switches UNISON on and stacks; Send Template brings every control back to its default
- Note-start clicks with real keys after a fresh template (amp interpolation 4): fast attacks clean, attack still snappy
