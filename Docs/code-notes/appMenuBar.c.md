# appMenuBar.c notes

## 1. Controls: the two looks (2026-12-11, 2027-01-01)

Picks how SynthLib's `render_dial()` and `draw_button()` draw the panel's dials and buttons (`set_dial_look()`,
SynthLib `utilsGraphics.h` notes §15), the same choice and wording as the Alikes' Controls menus. Shaded is the
default when nothing is saved; the other puts the skirt back on the dials. The flat Classic look went on 2027-01-01. It is saved as
`knobStyle` (1 Shaded, 2 Shaded + Skirts; an old 0 opens as Shaded) in Osmoser's own settings file (SynthLib's prefs under the name "Osmoser", opened in `main()`) and applied
there before the window opens. The dial drag mode stays Vertical: Osmoser has no drag-mode choice yet.

## 2. Controls: Tooltips (2027-01-01)

On unless turned off, by this item or the `?` key (graphics.c notes §26). Saved as `tooltips`, 1 or 0.
