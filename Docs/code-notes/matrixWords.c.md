# matrixWords.c notes

## 1. What it is

A sound's matrix put into words, and the changes a person would name. It draws nothing and sends nothing: it reads a
`tMatrixSound` and answers with text or with a list of edits (`tMwEdit`), so any page can use it. Names, columns, value
lists and laws are from `HakenMidi.h` and the User's Guide.

## 2. A formula in words

`mw_formula_words()` says what a formula comes to: "gate x Z pressure 0 to 0.5", "0.35 x shape 1 triangle x (...)".
W, X, Y and Z are each made into words, joined by the formula's operator, then the two ancillaries. Parts that are 0
are left out, and so is a factor of 1. What the words leave out: where the shelves begin and end, the transfer curve,
interpolation, persistence and reluctance; a blend is only said to be there. The FORMULAS page has all of it.

- A macro put on X, Y or Z stands in the hand's place, so its name is the one said.
- X in kHz counts octaves from its zero point, which our own pitch formulas put 48 semitones under middle C and then
  divide by 16. The words undo that, so such a formula reads "key pitch" and not "16 x key pitch x 0.25 x 0.25".

## 3. Which formula is free

A new formula goes in the first one nothing uses: not in a cell, muted ones included, and not by another formula as an
ancillary, a sample-and-hold shape or phase, or a blend. A blend's formula is numbered from 0 or 1 depending on where
one reads it, so both are kept. Formula V is taken when the note velocity comes from it.

A formula in use that has not been read yet might use others, so until they are all read none is free and the "New:"
choices are not offered. The editor reads those that the matrix uses, then those that they use.

## 4. Signed values

With its Neg flag 0 a height or shelf value is v / 100. With the flag set it is v / 100 - 1, so flag 1 and 49 is -0.51,
and flag 1 and 0 is -1.00 (measured 2026-11-23). `mw_signed()` and `mw_set_signed()` are the only places that know it.

## 5. Ready-made formulas

`mw_recipe()` starts from a fresh formula and gives the edits for one of: a fixed amount, gate, key pitch in kHz, Z or Y
while the key is down, a macro, and four that also set up a free shape generator (its type, speed and trigger cells).

Key pitch is the template's own (templateParts notes §2). Y spans all of the key's travel: a fresh formula's shelves
leave out the first and last sixth.

## 6. Columns by type

What a column is depends on the type of its Osc/Filter, bank or shape generator. Columns 3 to 8 of BiqBank and SineBank
are chosen one by one (`selected`). A column whose use rests on a choice this does not hold is called by its number.

## 7. Columns that a setting decides (2027-01-01)

ColModeA1/A2 and B1/B2 (Mat_Poke 94 to 97) choose what some columns of Banks A and B are: the graphs' uses in BiqGraph,
duty offset or even/odd in WaveBank, the spacing and spreads of ModMan and Additive. With "2T" a BiqGraph's width columns
become decay time and striking place. Kinetic's columns 5 to 8 are named by its own property stream (13 to 16, and 24
more for Bank B). Additive's eight columns, in order: in, F, sF|qF, B, I'|dF|pA|N, C, I, S (Preset Cookbook); the last
four are not confirmed on an instrument.
