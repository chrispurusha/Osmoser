# osmoserHelp.c - notes

## 1. What it is

Every word of Osmoser's tooltips, in tables matched as SynthLib's `controlHelp` matches (`*` anything, `#` a number, `|` or), the
first match winning. Only these tables: the words SynthLib has for every synth are about other dials of the same names, so a control
missing here has no tip rather than a wrong one. What each control does is from design.md, subtractive.c.md, fm.c.md and drum.c.md.

## 2. The matrix

A column's words come from its name and unit in matrixWords.c, so they follow the type a part is set to. One with no row here still
shows its full name, which its heading has no room for.
