# panel.c notes

The panel follows AllAlike's (`../AllAlike/Docs/panel-layout.md`) and Sn2Alike's `sn2Draw.c`, simplified for an
application window.

## 1. `layout()`

Sections flow left to right in signal order and wrap onto a new row when the next would not fit. Every control
takes one column; a section's width is its count of columns.

## 2. Two-option controls

A choice of two flips on the release (CT 2026-11-22). Where one of the two says the thing is not happening (OFF,
REST, BYPASS) the button is lit when on and dimmed when off; other pairs keep their colour.

## 3. `panel_drag()`

Vertical drag, a dial end to end in 200 units, a quarter of that with shift. The value runs unrounded while
dragging and is sent only when the displayed step changes.

## 4. Opening a list

A list opens on the press. Its release is not a choice unless the pointer has moved more than 4 units, which is
how a press-drag-release onto an entry still chooses it. SynthLib's menus make their choice on the release, so the
application must pass releases to them (graphics.c notes §6).

## 5. Modes and pages

Two rows of tabs: the modes (SUBTRACTIVE, HAKEN) in steel blue, then the selected mode's pages (OSC, FILTER,
GLOBAL) in green. Each mode remembers its page.

## 6. `hit()`

A choice answers only on its button (with draw_button's margin); a dial on its whole column, label and value
included. The column-wide area on a choice opened its list from well above and below the button.

## 7. Unavailable

A mode can be made unavailable: its controls are drawn in RGB_PANEL_UNAVAILABLE (grey means only that), and a
press on one calls the host's `unavailable()` instead of editing.


## 8. Envelope drawings
A section may carry a `tEnvelope` (SynthLib's envelopeView): it is drawn in three control columns to the right of
the section's controls, as on the Alikes' panels, in the section's colour (grey while the mode is unavailable). A
point under the pointer is lit (`panel_hover()`); pressing one and dragging moves its time and level through the
same dials, each edit going to the host as a dial turn would. The host says how the drawings read the dials
(`tPanelHost.envelope`).

## 9. Pages that draw themselves

A page with no sections draws itself (`drawPage`) and may take its own mouse: `press` is offered every press below
the tabs first, and once it says yes, the drags and the release go to that page until the button comes up. `hover`
sees every move. The HAKEN pages (hakenEditor.c) are built this way. `panel_show()` moves to a page from outside -
the matrix opens the formula page on a double-click.

## 10. Ids and resetting

A control's id indexes the value table directly, up to `PANEL_MAX_CONTROLS` (256): each template editor numbers its
controls in a range of its own (`graphics.c.md` §22). `panel_reset_mode()` puts one mode's controls back to their
initial values; `panel_reset()` does every mode.

## 11. Tooltips

The panel knows no words: it asks the host's `help` by section and label, and `tabHelp` for the tabs, as each is drawn. A tip has
the section, the label, the value and the words; a control without words has none.
