# templateParts.c - notes

The longer comments for `src/templateParts.c` and `src/templateParts.h`, numbered; the code refers here as `// notes §k`.

## 1. What is shared

The parts every template editor builds its formulas from: the `s_Form_Poke` ids, the value constants (shapes,
multipliers, heights, ancillaries) and the formulas both the subtractive and the FM editor write the same way -
pitch, envelopes, key depth - with the held-back pokes a drag sends. They came out of `subtractive.c` on 2026-12-18,
before the FM editor was written, and moving them changed no byte the subtractive editor sends (the whole template
send was recorded before and after with `OSMOSER_DUMP_SENDS` and compared). The derivations stay in
`subtractive.c.md`, where each was worked out; the sections below say what is shared and where.

## 2. Pitch

`tp_pitch_formula()`: the key's pitch in kHz from a zero point below the keyboard (`PITCH_ZERO`), times `anc1Val`,
times a ratio macro - `subtractive.c.md` §4. The subtractive editor passes `ANC_QUARTER` (an oscillator's ratio
macro reads 4 x the key at full); the FM editor `ANC_ONE`, so a ratio macro is ratio / 16 (`fm.c.md` §4). With
no ratio macro the key alone. Glide is the formula's interpolation, from the instrument's default 40 up
(`subtractive.c.md` §32).

## 3. Envelope formulas

`tp_env_formula()` writes a constant W - the gate or an SG shape - with up to two ancillary operations, a scaling
macro, persistence and its Blend macro, and W x (Y + Z) with Y and Z replaced by macros (`yMacro`, `zMacro`) -
`subtractive.c.md` §9, §40. With NegW the height is read as height / 100 - 1, so -1.00 is height 0; 0 already
means "unset" here, so `HEIGHT_MINUS_ONE` (128) stands for it. The amplifier's formula interpolates at 4, not the
default 40, which lagged a 10 ms attack by about as much again (`subtractive.c.md` §61).

## 4. Times

A stage's time is exponential on its dial between 10 ms and 10 s; the SG runs at 1 / time, which a macro gives as a
rate over 100 Hz (W x 100 x the macro) - `subtractive.c.md` §8. `tp_time_from_rate_macro()` is the inverse, for the
read-back.

## 5. Releases

Persistence's time constant as measured on the Osmose (findings 2026-11-23), interpolated in ln tau between the
measured points; 95 is the most a release may take, since 100 never lets a note go (`subtractive.c.md` §40).

## 6. Key depth

The amplifier's gate is gate x ((1 - t) + t x Z^n): Z the Osmose key's depth, t the Level control, the curve the
Z transform (SOFT squared, LINEAR, HARD square root), and the Sensitivity where Z reaches full - HEndZ twelfths of
its range, 12 (the aftertouch point) down to 3 (`subtractive.c.md` §20, §53).

## 7. Held-back pokes

A persistence or gate edit selects its formula, and the instrument answers each selection with the whole formula,
so a drag that sent every step flooded the port. `tp_hold_poke()` keeps the latest value per formula and kind and
`tp_send_held()`, called every loop, sends it at most every 40 ms (`subtractive.c.md` §15). One table serves both
editors; their formulas do not overlap in time, since only one layout is in the edit buffer.
