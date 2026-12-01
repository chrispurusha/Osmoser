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
with `force`, as soon as a configuration reply has arrived, whatever it holds. A testing aid. Two more:
`OSMOSER_BLOCKS=<mask>` sets the On buttons before that send, and `OSMOSER_BLOCKS_LATER=<mask>` switches them
once our layout is in, through the same path a button takes (§13).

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

Every template send (the Replace question, the Instrument menu, the test auto-send) re-reads the edit buffer 4 s
later (the instrument takes seconds to settle after a big rewrite: an earlier request came back with no cells) and,
if the layout is not all there, sends what is missing - up to three rounds, each re-read 4 s after it. While a
template is landing the check is against the panel's layout, not the one the instrument's m48 still describes.
Once it has landed the panel's values are sent again (they can be lost in a deaf spell too) and nothing is read
back: after our own template the panel holds the truth. Reading the instrument's values back at that point is what
once showed Delay Mix 0 on a sound whose delay was audible.

## 11. `keep_in_touch()`

Runs every loop (at least every quarter second): the keepalive once a second while connected, and a configuration
request when the instrument has announced a new preset.

## 12. Checking the formulas

When a template or block switch has landed, every formula of the layout is requested and compared with what was
written (`haken_formula_as_written()`); any that differ are sent again and checked once more. Formula writes are
lost in deaf spells as cells are, and with roles in fixed slots a lost write leaves another role's old formula
behind - measured: Osc 1's level formula still holding a detune formula, so its knob did nothing.

## 13. Block switches

An On button sets a flag that the loop takes: if the edit buffer holds our layout,
`subtractive_change_layout()` against the last configuration reply, then the same checking as a template;
otherwise a whole template. Measured on the Osmose, default blocks to Osc 3 on and Unison off: about 1.5 s of
silence, where a whole template cost 20 s and more.

## 14. The DSP readout

The header ends with the instrument's processing usage per DSP, from the heartbeat (subtractive.c notes §52),
red at 92% or more: past 100% the instrument drops voices. The heartbeat reading misses peaks - with a ladder filter
the Osmose said "Reduce Polyphony" (Task 10) 67 times in 10 s while reporting DSP 1 at 60% - so each Task 10 also
shows "REDUCE POLYPHONY" in red for 3 s.

## 15. Fresh template

`osmoser_send_fresh_template()` is what the menu and the replace confirmation call: the panel to its defaults, then
`osmoser_send_template()`. The layout-change path calls the plain one, which keeps the panel's values. See
subtractive.c notes §60.

