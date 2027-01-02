# hakenFile.c

## 1. The file

Text, a line for each thing: `cell row column value digits`, `formula n` and its 128 values, and the stores of
`hakenShared.h` by name. An unknown line is passed over, so an older Osmoser opens a newer file. Opening sends only what
differs from the sound in the instrument, as one undo step. Nothing is stored in the instrument.

## 2. Complete sounds only

Formulas are read one by one after a preset is chosen. Saving waits until every one the sound uses has been read.
