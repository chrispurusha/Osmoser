# hakenPresets.c

## 1. The lists

Read when the page is first shown and after a Store, never by themselves otherwise: the instrument's own list is long. A
column is one of the instrument's banks of sixteen, until a search or a category leaves only some of them.

## 2. Knob names

`EnvAmt_envelope_amount`: what the instrument's small screen shows, then the whole with "_" for a space. What is typed here is
the whole, and its first word becomes the short one.

## 3. Loading and storing

Load: BankH, BankL, program change, as the instrument listed it. Store, after a confirmation and only to a user slot: the
Name stream with ".n", its place in its bank of sixteen (the name before it at most 20 letters), BankH 0, BankL 0, ccStore
with the slot, then the program change that selects it. It is the only thing in Osmoser that writes to the instrument's
memory.
