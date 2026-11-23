# graphics.c notes

## 1. What the edit buffer holds

There is no template button. `follow_edit_buffer()` decides from each configuration reply: our layout (the
panel reads it back and edits it) or another sound (the SUBTRACTIVE page is grey, and the first touch on a control
asks whether to replace the edit buffer with the template). The header says which. The decision is by the matrix,
not the name, so a subtractive sound stored and renamed is still recognised (owner, 2026-11-23). "Send Subtractive
Template" stays in the Instrument menu for starting over on purpose.

## 2. The loop

Waits for events with a quarter-second timeout. The MIDI thread wakes it (`wake_graphics()`) when something
arrives, so the header follows the instrument.

## 3. `kPages`

The subtractive page's section count is an extern constant from another file, so it cannot appear in a static
initializer; `init_graphics()` fills it in.

## 4. `OSMOSER_SCREENSHOT`

Writes the app's own frame to a PNG once, about a second after start: a way to check the panel without capturing
the screen.

## 5. `OSMOSER_AUTOSEND`

Sends the template once the edit buffer has been read back (so the values written are the instrument's own), or,
with `force`, as soon as a configuration reply has arrived, whatever it holds. A testing aid.

## 6. Releases go to the menus

SynthLib's context menus (the menu bar's and the panel's lists) choose on the mouse release. The first version
passed only presses to them, so no menu item did anything - Quit included. A release goes to them while one is
open, except the release of the press that opened a panel list (panel.c notes §4).

## 7. `follow_edit_buffer()`

Runs every loop. A new configuration reply (its serial changed) sets the page's state; when it is our layout the
panel takes the reply's values and the formulas the reply does not carry (`kSubtractiveFormulas`) are requested,
and their replies fill in the rest. Not while a dial is being dragged.

## 8. Re-reading

The configuration is asked for on connecting, after sending the template, and whenever the window comes to the
front - the Osmose may have changed sound meanwhile. Whether the instrument reports a preset change by itself is
not known yet (to-test).


## 9. Which formula replies are read back

Editing a formula (a Release dial's persistence) starts with FormSel, and the instrument answers every FormSel
with the whole formula. Taking those echoes as read-back put the dial back to a value a step or two old while it
was dragged - the flicker the owner saw. Formula replies are now read back only after the read-back has asked for
them (`gFormulasAsked`, cleared when all have come), and never during a drag.

## 10. `osmoser_send_template()`

Every template send (the Replace question, the Instrument menu, the test auto-send) re-reads the edit buffer
afterwards and, if the layout did not all land, sends it once more. Even paced, a send has now and then come back
with cells missing (the four filter-envelope cells, once).

## 11. `keep_in_touch()`

Runs every loop (at least every quarter second): the keepalive once a second while connected, and a configuration
request when the instrument has announced a new preset.
