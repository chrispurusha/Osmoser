# appMenuBar.c notes

## 1. Controls: Classic Look / Shaded Look (2026-12-11)

Picks how SynthLib's `render_dial()` and `draw_button()` draw the panel's dials and buttons (`set_dial_style()`,
SynthLib `utilsGraphics.h` notes §15), the same choice and wording as the Alikes' Controls menus. Shaded is the
default when nothing is saved; Classic is the flat look Osmoser had before. It is saved as `knobStyle` (0 Classic,
1 Shaded) in Osmoser's own settings file (SynthLib's prefs under the name "Osmoser", opened in `main()`) and applied
there before the window opens. The dial drag mode stays Vertical: Osmoser has no drag-mode choice yet.
