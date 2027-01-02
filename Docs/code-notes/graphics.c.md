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
with `force`, as soon as a configuration reply has arrived, whatever it holds. A testing aid. `OSMOSER_TEMPLATE=fm`
sends the FM template instead of the subtractive one. Two more: `OSMOSER_BLOCKS=<mask>` sets the subtractive On
buttons before that send, and `OSMOSER_BLOCKS_LATER=<n>` switches the layout once ours is in, through the same path
a button takes (§13) - the subtractive block mask, or, when the buffer holds the FM layout, the algorithm (0-7).
`OSMOSER_SET_LATER="id=value,..."` sets panel controls once our layout is in, as a drag would (the panel's ids,
normalised values), and then asks for the configuration, so the log says whether the layout is still recognised.
Both `_LATER` aids fire as soon as the panel is live again (§18), which can be during the formula check - where a
player could act first.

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

## 10a. An empty read-back is asked again

Timed 2026-12-03 (findings, "Upload timing"): the first read-back after a template came back with no matrix cell
at all, though the layout had landed - a reply a moment later showed it whole. Taking it at its word sent round 2's
mend, 220 messages paced 300 ms a cell, and the values then waited 17 s behind it. A read-back with an empty matrix
while a template is landing now asks again 1.5 s later instead; it still uses up one of the three checks, so a
template that truly did not land is mended on the next.

## 10b. Replies nobody asked for, and dropping what is queued

The instrument sends its configuration by itself while a template goes in: once just after the clear (an empty
matrix) and again once the last routing cells have landed (2026-12-03, "Upload timing" in findings). Both arrive
long before the check Osmoser asked for, which waits behind the whole layout and the 4 s settle. The first used to
be taken as the check's answer and started a needless mend; §10a's re-ask covered it only partly. Now a "not ours"
configuration that comes before the check has gone out is logged and otherwise ignored - it uses up no check and
starts no mend. A configuration showing the template whole is taken whenever it comes: it is the instrument's
current state, and the routing cells go last, so a whole layout means the whole send is in. Everything still queued
then - the settle pause, the check's request, a mend - is dropped (hakenMidi.c notes §12) and the values go at once.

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


## 16. Following a transfer

`gWatch` follows one transfer at a time, for the pop-up (transfer.c notes §1). It counts from what the transfer
does, not from a guess:

- **Upload** (`osmoser_send_template()`, a block switch): the messages of the send, counted with
  `haken_midi_sent()` against the number scheduled (hakenMidi.c notes §11); then the settling pause before the check,
  by the time left in the send queue; then the read-back's reply (below); then, once the layout has landed, the
  values going out and the formulas coming back for checking (§12), k of N. Each round of "what is missing" (§10)
  says so. It fails when the layout has not landed after the last round, or when formulas still differed when the
  checks ran out (they were sent once more, unchecked).
  The values can sit behind a pause still running when the read-back answers (a bank change's or a routing cell's,
  subtractive.c notes §27), and the count stayed at 0 meanwhile, which looked stuck; the wait now shows as its own
  countdown, from the time left in the queue when the values were scheduled (2026-12-03).
- **Download**: a configuration request from Instrument > Read Current Preset, from connecting, or because the
  instrument announced another preset (§11); then, on our layout, the formulas the read-back asks for. The
  re-read when the window comes to the front is not shown: it would put the pop-up up at every click into the window.
  An upload's own read-backs are part of the upload.

A configuration reply has no length of its own, so its bar is the messages received since the request went out,
against the size of the last whole reply (0.97 at most until the reply ends with its Name stream); before the first
reply there is no bar, only the count. Timeouts: 15 s from the request going out to the whole reply, 10 s with no
further formula coming back. The instrument's heartbeat keeps messages arriving, so silence on the port could not be
the test. A transfer also fails if the port goes away.

`OSMOSER_PORT=<part of a name>` (main.c) connects to that port at start instead of the first haken port: with a
virtual port it tests all this without opening the instrument's own.

Addendum 2026-12-03: a stage whose messages are queued behind earlier ones used to read "0 of N" until the queue
reached them, which looked stuck. It now reads "Waiting for K earlier messages to go", K counting down.

## 17. The value check (a test aid)

With `OSMOSER_TIMING` set, 3 s after an upload has finished Osmoser asks for the configuration once more and,
when it comes, reads it into the panel, logs every control whose value differs from what the panel had sent, and
puts the panel back. It shows whether values sent straight after the routing cells (§10b) landed or were lost to
the instrument's deaf spell. Some controls may not survive a round trip exactly; a value lost reads as a large
difference, often back to the instrument's old one.

## 18. The panel greys while a send is in flight

From the start of an upload or block switch until its layout and formulas have been checked, the panel is
unavailable (panel.c notes §7): grey, and a press does nothing. A block switch pressed while an upload or another
switch was still going in started a second send on top of the first; that is one of the two ways the Osmose was
seen to go silent (2026-12-07, todo). Reads leave the panel live, and the progress box stays non-modal
(transfer.c notes §3), so a long transfer can still be watched and closed.

Since 2026-12-18 the panel comes back as soon as the layout is seen whole, while the formulas are still being read
back and compared (about 2.4 s for the FM template's 30): values and formula edits made then are safe, since every
single-id edit updates what the check compares against (hakenProtocol.c notes §4) and anything it resends is that
record. A switch of blocks or algorithm pressed then waits: the panel shows it at once, and it goes to the
instrument when the check has finished, never on top of it. Nor is the panel read back from a configuration that arrives during the
check (the instrument sends its own): the first try took the algorithm back from it, so the waiting switch went
out as no change at all, and a value edited in that window would have been undone the same way.

## 19. `OSMOSER_PAGE`

`OSMOSER_PAGE=1,0` opens on mode 1 (SUBTRACTIVE), page 0 (OSC); `0,1` is HAKEN's FORMULAS - with `OSMOSER_SCREENSHOT`, a way to see a page
without clicking to it. Keys and typed characters go to the HAKEN pages (hakenEditor.c) unless a menu or dialog is
open; Cmd-Q still quits.

## 20. The layout warning only on a template's tab

Whether the edit buffer holds a template's layout ("subtractive layout, editing" / "not an FM layout") is said in
the header and in the read pop-up only while that template's tab is showing; the HAKEN tab edits any
preset, so there it would only alarm (owner, 2026-12-18). Moving to SUBTRACTIVE shows it at once, since the header
is drawn every frame.

## 21. Formula counts in the timing log

With `OSMOSER_TIMING`, each template send and block switch logs how many formulas and formula ids it wrote, what
those formulas would have cost whole, and the messages scheduled in all - the measure for hakenProtocol.c notes §4.

## 22. Template editors

Each tab that writes its own layout (SUBTRACTIVE, FM, DRUM) is a `tTemplate` (`template.h`): its send, mend, layout change,
recognition, read-back and panel callbacks. `kTemplates[]` gives each mode its template (HAKEN has none). The edit
buffer is held by at most one: on every configuration reply each template's `matches()` is tried, and `gHeld` is
the one that says yes, or NULL. While a template of ours is landing only that one (`gSending`) is asked, through
`matchesIntended()`, since the layout description arrives with the values after the cells. A template's tab is
editable only while the buffer holds its layout; a touch on its grey panel offers to replace the sound with it.

The panel has one id space: the subtractive controls are 0-83, the FM controls from 128 and the drum's from 192
(`PANEL_MAX_CONTROLS` 256), so a control's id says whose it is, and the panel's `changed`, `text` and envelope callbacks are passed on by
range. A fresh template resets only its own tab (`panel_reset_mode()`), so sending FM keeps the SUBTRACTIVE tab's
settings.

## 23. Letting go of a send

A send that cannot finish - no reply within 15 s, formulas that never come back, a layout still incomplete after
three rounds, the instrument gone - lets go of everything: what is still queued is flushed (hakenMidi.c notes §12)
and the pending, check and verify flags are cleared. Before 2026-12-18 only the pop-up closed: the template tabs
stayed grey until a restart, and the next configuration - perhaps a preset the player had chosen meanwhile - was
still taken as the send's check, and "what is missing" mended over it.

MatOp 125 is NOT a sign that the player chose another preset: the instrument sends it by itself when it rebuilds
its voices - All Sound Off on channels 1-4, then MatOp 125 and 119 - and did so twice during one FM template send
(2026-12-18, monitored), though not during another. A send that gave way to it stopped itself at 3.2 s. So a
MatOp 125 only asks for the configuration again (§11); during an upload that request is one more check the
upload absorbs.

## 24. Finding the instrument by itself (2026-12-29)

The port was looked for once, at the start, so an Osmose switched on or plugged in later was never found until
Instrument > Find Instrument, and one that went away still counted as connected. `follow_port()` now looks once a
second: with nothing connected it tries the port last asked for (the one chosen under Port, or the instrument's own
names), and when the connected port is no longer listed it lets go, which greys the panel. A port can be there before
the instrument is ready to answer, so until a first configuration arrives it is asked again every `ASK_AGAIN_S`,
quietly; the pop-up is only for a connection the user asked for, or the one at the start.

## 25. `OSMOSER_HAND`

A hand for tests: `OSMOSER_HAND="click x y;drag x y x2 y2;key a;wait 2"`, in the panel's own units, a step every half
second from six seconds after the start. With `OSMOSER_SCREENSHOT` it shows what a click leads to, without the pointer.

## 26. Tooltips

SynthLib's `tooltip.h`: a frame begins with `tooltip_begin()`, everything drawn offers its words, and the tip is drawn over the
panel and the menu bar but under menus, alerts and the transfer pop-up. An open menu or an alert covers them all. The loop sleeps
up to a quarter of a second, less when a tip is due sooner, and draws a frame then and when the pointer comes or goes; a tip
adds no other drawing. `?` turns them on and off, last of all, so a cell being typed in has every character first.

`OSMOSER_HAND="hover x y"` rests a pretended pointer there, for a picture of a tip.

## 27. Mouse releases and the file browser (2027-01-01)

A release goes to whichever pop-up is modal, not only to an alert: the file browser acts on it. Its scroll bars have the
pointer before the panel does.
