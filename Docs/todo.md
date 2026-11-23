# Osmoser - to do

Things to do. ONE LINE PER ITEM - keep it that way. Measurements, reasoning and history go in `findings.md`;
built-but-unchecked work in `to-test.md`.

## Next

- Subtractive: Z (pressure) and velocity on the amp envelope; key tracking on the cutoff; a negative filter envelope amount
- Subtractive: envelope curves (SG gentle/steep shapes) and attacks under 10 ms (W x1000 or a second multiplier)
- Subtractive: filter cascade (12/24/36/48 dB) and the two ladder filters - find which OscFilOpt/FilExtrm values select them
- Subtractive: the phase generator (7 SAWS) needs its OscFilOpt "Sum of 7" option set, or it is nearly a sine
- Subtractive: PWM oscillators (10.36) - find their OscFilTyp or OscFilOpt values
- Subtractive: OSC fine tune (X Trim, .05 cent steps) and a noise source in the mixer
- Subtractive: decide what to do with the previous preset's recirculator, convolution and master settings when sending the template (clear, or a GLOBAL/EFFECTS page)
- Save and load the panel as a file
- Instrument menu: show "no port" and "Haken Editor holds the port" clearly; reconnect after sleep and replug
- App icon (still SynthEdit's) and About box
- Recognise layouts written by older Osmoser versions, or say why a near-match is refused
- If the keepalive does not make the instrument announce preset changes, poll the configuration (or the name) every few seconds

- Subtractive: glide (portamento) for MONO leads
- Subtractive: key depth or aftertouch (Y) to the filter, and a velocity-like option (Z initial)

## Later

- HAKEN mode: matrix grid and formula editor; reader for a whole preset (matrix with MatDecHi/Lo, every formula by FormSel, streams, macros, name and ConText)

- Find how the Expressive E side lists and loads the Osmose's own presets (which of the other four ports, which protocol)
- Preset files: save the read structure; send a preset to the engine; read the Haken Editor's .mid archives for their names and ConText
- Matrix and formula view (the full editor), after the analogue panel
- Continuum and EaganMatrix Module: check the probe and reader against them if one is available
- Windows build, as the other SynthLib applications
