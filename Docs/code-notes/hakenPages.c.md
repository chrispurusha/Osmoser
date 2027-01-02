# hakenPages.c

The HAKEN mode's pages of controls: MASTER, CONVOLVER, PLAYING, MIDI and BANKS.

## 1. `tItem`

One row per control: its section, label, where its value is (a store and an id, `hakenEditor.c` notes §14), its range and
how it is said. A row may be one field of a byte (`bit`), a list whose values do not follow on (`values`), shown only while
another setting has a value (`shown`, `banks`), or named by another (`name`). A new setting is one row.

## 2. Order and lists

Sections follow the signal. The master chain is Pre, compressor or tanh, limiter, first convolution, recirculator, second
convolution, tilt EQ, Post. The grid is 0 (twelve equal), 1 to 50 equal steps, 60 to 71 just intonation from a key and 80
to 87 the user's own.

## 3. Banks

BANKS shows one bank at a time. `eForStream`: Bank B's ids are 24 after A's in the property streams. `eForPair`: the
Mat_Poke id of each is given, and Bank C has Bank B's. Bank C's first four types are delays and get bits of their own.

## 4. Scales

BiqBank and SineBank settings are stored 0 to 100 over the range the User's Guide gives. A fresh sound holds 50 for the
even/odd ratio, whose default is neutral, and for the width of a peak, whose default is 1.0 of 0 to 2. It also holds 50 for
a peak's level, whose default is 0.0, so that runs both ways from the middle. Not yet checked on the instrument by ear.

## 5. Writing a page again

The panel reads `page->count` and its sections each frame. They are written again when what is shown changes, never
while a control is held or a menu is open, because the panel keeps a pointer to the control.

## 6. `OSMOSER_HAKEN_TEST`

Also names every control without a tooltip. "Dial 1" to "Dial 4" are expected: the type always renames them.
