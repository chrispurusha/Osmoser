# hakenEditor.c notes

The HAKEN mode: the whole EaganMatrix edited live (design §9). Pages: CONNECTIONS (connections.c),
MATRIX and FORMULAS; GLOBAL is held for the C1/C2/C3 controls.

## 1. Sources

Everything on these pages is named and numbered from `HakenMidi.h` (rows, columns, ccMatVal values, s_Mat_Poke and
s_Form_Poke ids and their value lists) and the User's Guide (chapters 6-8). The layout is Osmoser's own.

## 2. `gView`

The edit buffer as the last configuration reply said, with our own edits laid over it at once, so the page follows
a key press without waiting. A new configuration reply replaces it whole - it is the truth. Formula replies are
copied in as they arrive, except the formula being edited (§6).

## 3. Reading formulas

The configuration reply carries no formulas (findings 2026-11-23), so on the HAKEN pages, after each new reply,
every formula the matrix uses (and the one on the FORMULAS page) is asked for with FormSel, two requests out at a
time (`READ_AHEAD`); a request with no answer in 0.6 s is given up. A formula the matrix does not use is a fresh one
(findings 2026-12-18) and is read only when chosen, or
when one that was read turns out to use it (matrixWords notes §3). Nothing is asked while a transfer is running (the subtractive
editor's upload) or while a control is being dragged.

Why two: the instrument answers about one formula every 57 ms however many are waiting - all 44 asked at once
come back whole in the same 2.5 s - but asking one at a time adds a round trip each (4.4 s), and a long queue makes
a formula the user clicks wait behind it. Two reaches the floor. `OSMOSER_READ_AHEAD` and `OSMOSER_READ_TIMEOUT` change
them for a test; with `OSMOSER_TIMING` the log gives the time, a checksum of what was read and how many ids of each
formula differ from a fresh one.

## 4. The matrix page

Rows and columns are grouped as `HakenMidi.h` groups them, with a gap between groups; the separator column 11 is not
drawn. Each column group is headed by its current type (Osc/Filter type, bank type, SG type), and the column names
under it; the row labels follow the same types and the Audio/Sub row types. A cell shows its formula (A..V, A'..V'),
W X Y Z, a constant 1-9 or .0001-.9999 (trailing zeros dropped after two digits), or x^2 / x^3; a muted cell is
dimmed and struck through.

Keys follow the User's Guide §8.1 where it has one: a letter places that formula, ' straight after it makes it the
primed one (A'), W X Y Z the predefined formulas, 1-9 a constant, '.' then up to four digits a decimal (Return, or
the fourth digit, sets it), Delete clears, Space mutes, Escape deselects. The Guide's Left/Right arrows step the
value; Osmoser uses the arrows to move round the grid and + / - to step, skipping the decimal. A click on the selected
cell opens the list of everything a cell can hold; a double-click on a formula opens it on the FORMULAS page. The
line under the grid names the row and column under the pointer (or the selection) in full, and says what the cell's
formula comes to. Cells with the same formula as that one light up.

Every key has a button under the grid: CHOOSE, MUTE, CLEAR, COPY, PASTE, OPEN FORMULA, and CONNECTIONS for that part.
USED ONLY leaves out rows and columns with nothing in them, so what is left is drawn larger.

Clicking a heading chooses: an Osc/Filter group's type (top line) or option - cascade, PWM law, phase-generator and
Jenny variants, ladder kind, and Extreme (bottom line); a bank's type, from the types `HakenMidi.h` allows in that
bank; an SG's type. Row labels do the same for Osc/Filter rows, banks and the Audio/Sub row types. Changing an
Osc/Filter type puts its option back to 0.

## 5. Menus and long lists

Every choice opens SynthLib's context menu, one at a time, its items' `param` the value to set. Names are indexed
by value, so a list with gaps (bank C's types, the cell values) leaves the gaps empty and they are skipped. Lists too
long to write out - SG sources, SG shapes with the sample-and-hold formulas, phase modulation, macros, ancillary
values, formulas - are built once at start.

## 6. Writing a formula

One s_Form_Poke pair (or a sign flag and a magnitude for the signed values: the Neg flag first, since "no effect
until idHeightW received"). FormSel goes before the first poke of a gesture and not again during a drag - the
instrument answers every FormSel with the whole formula (findings 2026-11-23), and a reply per drag step is a flood.
That reply may describe the formula before the poke, so replies for the edited formula are not copied in until it is
read again on purpose, 0.3 s after the last edit.

## 7. The formula page

W, X, Y and Z side by side, then the rest of the formula (operator, ancillaries, interpolation, persistence,
reluctance, blend) in one column. X, Y and Z each have a shelf graph - SynthLib's breakpoint graph: a left shelf at
VBeg up to HBeg (0..12), the transfer curve to HEnd, a right shelf at VEnd. Its two ends drag; the curve between them
is 12 fixed points drawn from the transfer choice (an impression, not the instrument's exact law; X's Octaves and kHz
are drawn straight). Vertical is -1.00..1.00 in 0.01 steps.

"Editing PRIMARY / SECONDARY" switches the values that have a secondary (height, the shelf heights, interpolation,
persistence, reluctance - blue labels) to their secondary ids; the shelf positions and everything else are shared.
"Copy formula from..." sends ccFormCopy after FormSel: 0 copies primary to secondary.

A field that only applies sometimes shows only then: the SG shape and phase for an SG source, the tap for a delay
source, the scaling macro for Macro scaling, blend's formula or macro by its mode.

A signed value is v / 100, or v / 100 - 1 with its Neg flag (matrixWords notes §4). Until 2026-12-30 this page read a
flag as a plain minus, so negative values were shown and written wrong.

## 8. The formula list

A..V and A'..V' in two columns: red where the matrix uses it, white where the Thumbnail stream lists it, grey
otherwise. A formula not in the matrix is lost when the preset is stored (User's Guide §8), and the page says so.

## 9. Widgets

The value chips are SynthLib's `draw_button`, as the panel's choices; the shelves SynthLib's `graph_draw`; the lists
SynthLib's context menu. The matrix grid is new and drawn with the same primitives. The pages' own buttons
(`page_button()`) stay down while held and act on the release, if it is still over them.

## 10. `OSMOSER_HAKEN_TEST`

A self-test against the instrument: in cell Noise > SG5 T (row 0, column 60), which must be empty, it writes the
decimal .1234, mutes it and clears it, asking for the configuration after each and checking the cell; then nudges
formula A's height by 0.01 and puts it back, reading the formula after each. It writes only the edit buffer.
Passed on the owner's Osmose, firmware 10.52, 2026-12-18.

## 11. The same sound for others

`in_words()` gives `gView` as the `tMatrixSound` that matrixWords.c and connections.c work on, with the sound's own macro
names. `conn_*` are the CONNECTIONS page's host: its edits go through the same `set_cell()`, `set_mat_poke()` and formula
writes as the other pages', as one undo step.

## 12. Undo

The instrument has none, so the editor keeps the matrix, its settings and the formulas as they were before each edit; a
whole drag is one step. Undo sends only what differs from what is shown now. It reaches every HAKEN page, not the other
tabs, and is forgotten when the sound's own text changes, since that is another sound.

A formula that had not been read when a step was kept is not put back: undoing "New: ..." empties the cells and leaves the
formula's new contents in a formula that nothing uses.

## 13. Tooltips

Headings, row labels, buttons, fields and the formula list have them; a cell only when it holds something, since the line under the
grid names every cell at once. The words: osmoserHelp.c.md.

## 14. Stores (2027-01-01)

Every setting that is a number with an id is in one of `hakenShared.h`'s stores: channel 1 controls, the tuning grid, the
six macros, `s_Mat_Poke`, the convolution, the Kinetic and BiqBank/SineBank properties and the three graphs. `he_get()` and
`he_set()` are the one way to read and change them, whichever page asks, so each change is sent once, kept in the view and
undoable. The instrument leaves a property stream empty when the sound does not use it; `unsaid()` then gives what the
instrument itself starts from, and the first write fills the view.

A preset's name and its text are streams of their own (`he_set_text()`), up to 32 and 256 letters. `he_macro_key()`: a
preset names knobs v and vi as `v=`/`vi=` or as the older `g1=`/`g2=`, and is written back the way it was read.

Undo leaves alone the pedals and the low halves of the macros (`he_ch1_is_setting()`).

## 15. Knobs turned on the instrument (2027-01-01)

A knob turned on the instrument sends its channel 1 control. `follow_live()` takes only what differs from the last time it
looked, so an edit made here meanwhile stays, and writes it into every undo step too: an undo is not to turn the
player's knob back. It waits while something is being dragged.

## 16. Watching a formula (2027-01-01)

The instrument reports a matrix point's formula about ten times a second (`s_Float`) after Row, Col, MatOp 127 and
MatOp 108. It reports nothing when 108 follows a FormSel, and an edit can end it, so it is asked again after a second of
silence. MatOp 107 ends it: when WATCH is switched off, another page is shown or the formula is not in the matrix.
Selecting a matrix point moves the instrument's formula selection, so `gFormSelSent` is cleared.

## 17. The matrix by mouse (2027-01-01)

A cell dragged onto another moves there, and with Alt is copied; one undo step. The menu of a chosen cell therefore opens
on the release, when it was not dragged. In the headings, a bank's second row opens BANKS for it, MASTER opens its page,
and the two recirculator columns offer the dials they can move.
