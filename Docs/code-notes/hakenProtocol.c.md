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

## 4. Formulas as written

`haken_formula()` and `haken_formula_poke()` keep every formula's values as last written, so a read-back can be
checked against them (graphics.c notes §12) and a lost one re-sent. With `haken_formula_skip_unchanged(true)` a
formula whose values are unchanged is not sent at all, and one that changed sends only the ids that changed -
only while the instrument is known to hold what was written (a block switch on our verified layout), never for a
fresh template, since another preset may have been loaded in between. A partial Form_Poke stream changes only the
ids it carries (the HAKEN editor's single pokes rely on the same). Formula 0 is a role not in the layout and is
never written. `haken_formula_counts()` gives how many formulas and ids have been written, for the timing log
(graphics.c notes §21).

A fresh template still sends every formula whole: clearing the matrix (MatOp 125) leaves the formulas as they
were (findings 2026-12-18), so there is no known base to send differences from.

## 5. `haken_matrix_decimal()` and `haken_matrix_mute()`

A decimal constant is MatDecHi (tenths and hundredths, 0..99), MatDecLo (thousandths and ten-thousandths, left out
when zero), then MatVal 49 - ".25" is MatDecHi 25, MatVal 49. A point is muted and unmuted with MatOp 122 / 123
after its Row and Column (HakenMidi.h; 121 toggles, which Osmoser avoids so a repeated send cannot undo itself).

## 6. `haken_formula_differences()`

How many of a formula's ids differ from `kFormulaBase` - the formula the instrument reports for one never set. For
the timing log, and the measure behind sending formulas as differences (design §9.4).

## 7. `haken_program()` (2027-01-01)

A message here is three bytes, and a program change is two: the third is not sent (`message_length()` in the senders).

## 8. A preset's text (2027-01-01)

`i=Cutoff_cutoff ii=... g2=...` on the first line, then `C=` and the category tags, then `A=` and the author.
`haken_text_with()` changes one of them in its place, or adds it: a knob's at the end of the first line, the others on a
line of their own.
