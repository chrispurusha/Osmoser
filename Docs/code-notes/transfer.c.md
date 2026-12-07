# transfer.c notes

## 1. The transfer pop-up

A box in the middle of the window while a patch goes to the Osmose or comes from it: a title (what is being
transferred, and which way), one line saying what is happening now, and a bar for how far that has got. It says
"Done" for a moment and closes; a failure stays, in red, until clicked or Escape. What a transfer waits for and how
far it is are worked out in graphics.c (notes §16); this file only draws and holds the words. SynthLib has no
progress dialog, so it is an application pop-up registered with `synthlib_popups_register()` - nothing in SynthLib
changed for it.

## 2. Shown after 0.3 s

A configuration read takes a few tenths of a second, and the instrument announces every preset chosen on it. A
pop-up for each would flash, so a transfer is drawn only once it has run for 0.3 s, and a transfer that ended
before that closes unseen. Its result still goes to the log.

## 3. Not modal

The panel behind stays usable: a transfer can take 20 s and more, and the old behaviour let the owner keep working. Since 2026-12-07 the panel greys while an upload or block switch is going in (graphics.c notes §18); during reads it stays usable.
A click on the box is the box's own, and closes it once the transfer has finished. It closes on the press, because
graphics.c hands releases to the pop-ups only while a menu or alert is open (graphics.c notes §6). It sits under the
menus and alerts (layer 150), so a menu opened over it, or the Replace question, is in front.

## 4. Drawing only while open

`synthlib_popups_render()` calls every registered pop-up's draw function every frame, open or not, and leaves each
to return at once when it is down (the library's own pop-ups all do). The first version of this one did not check,
so once a transfer ended its last box went on being drawn for good, on uploads and reads alike. The draw now starts
with `popup_active()`.

## 5. OSMOSER_TIMING

A test aid (2026-12-03): with `OSMOSER_TIMING=1` each stage of a transfer is logged to stderr as it starts, with the seconds since the transfer began - the stage being the text up to its first colon or bracket, so a count ticking up is not logged each time. For timing an upload phase by phase.
