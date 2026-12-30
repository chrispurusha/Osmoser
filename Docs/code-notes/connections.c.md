# connections.c notes

## 1. What it is

The CONNECTIONS page: the matrix as sentences rather than a grid. Left, the parts of the sound, dim when nothing uses
them, with where each one goes. Right, the chosen part: what goes into each of its inputs and where its output goes, a
line a connection - source x amount, the amount in words, how many cells share that formula - with EDIT (the formula's
page), MUTE and REMOVE. "+ ADD" offers sources or places, and the new cell starts at a value that suits its column.

It holds no sound. A `tConnectionsHost` lends one and takes the edits, so every change is an ordinary matrix edit, and
the MATRIX page shows the same cells.

## 2. Direct rows and Multiply

Direct +, Direct - and Multiply are not sources: they read "Plus", "Minus" and "All of it times".

## 3. The amount's menu

W, X, Y and Z by what they are, a number, the row squared or cubed, then what makes a new formula ("New: ..."), then every
formula in use with its words. A formula used in several places changes in all of them, so one shared is also offered as
"a copy, for here alone".

## 4. Dragging a number

A cell holds .0001 to .9999 or a whole 1 to 9. The drag goes through .01 to .99 by hundredths and then 1 to 9, ten
steps each. Shift is three times as fine.
