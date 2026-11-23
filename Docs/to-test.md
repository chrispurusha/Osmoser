# Osmoser - to test

Finished code that is built but not yet checked against the instrument. Confirmed: delete the line. Failed: move it
to `todo.md`.

- `osmose_probe monitor` while playing and turning the Osmose's knobs: which messages arrive on the haken port
- Play across the keyboard: both oscillators at concert pitch everywhere; Octave and Semi as marked
- Each control by ear: OSC types and Shape (S 0.8 on INT DSF should sound like a saw), Octave and Semi, the two mixer levels, every filter type, Cutoff 20 Hz-10 kHz and Resonance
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
