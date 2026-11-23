# hakenProtocol.c notes

## 1. `kFormulaBase` and `haken_formula()`

A formula is written whole: every s_Form_Poke id, in the order the instrument itself sends them when a formula is
selected (ch16 FormSel; findings 2026-11-23), with the caller's overrides put in place. Writing only the ids that
matter would leave the rest of whatever formula was there before - a Y or Z component, a blend, an ancillary
operator - still acting. The order matters too: HakenMidi.h says idSgW must precede idHeightW and a Neg flag has
no effect until its value arrives, and the instrument's own order satisfies both. The base values are formula A of
a factory preset with its W height zeroed and no macro.

## 2. `haken_text_stream()`

Text streams carry two characters per poly pressure message, zero-padded when odd, and end with cc56 127.

## 3. `macro_cc()` and `haken_macro()`

From HakenMidi.h's SSL_ch1_ch2: i..vi are cc12..17 (0..1, 1.0 = 127 << 7); m7..m30 are cc40..63 and m31..m48
cc102..119, bipolar about 0x2000. The low 7 bits go first, in cc86 (FracPed). m49..m90 use cc97 instead and are
not needed yet.
