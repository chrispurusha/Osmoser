/*
 * Osmoser - an editor for EaganMatrix instruments.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/transfer.c.md - "// notes §k" refers there.

#ifndef __TRANSFER_H__
#define __TRANSFER_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// notes §1: the pop-up that shows a transfer to or from the instrument
void transfer_init(void);                                      // registers the pop-up with SynthLib
void transfer_begin(const char * title);                       // a new transfer; replaces any shown
void transfer_stage(const char * text, double fraction);       // fraction < 0: no bar, only the text
void transfer_done(const char * text);                         // shown a moment, then closes
void transfer_failed(const char * text);                       // stays until clicked
bool transfer_running(void);                                   // begun and neither done nor failed

#ifdef __cplusplus
}
#endif

#endif // __TRANSFER_H__
