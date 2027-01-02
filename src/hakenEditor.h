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

#ifndef __HAKEN_EDITOR_H__
#define __HAKEN_EDITOR_H__

#include <stdbool.h>
#include <stdint.h>

#include "panel.h"

#ifdef __cplusplus
extern "C" {
#endif

// The HAKEN mode: the whole EaganMatrix, edited live (design §9)
#define HAKEN_EDITOR_MODE    (0)        // its index among the panel's modes: first, and shown at start

extern tPanelPage     kHakenEditorPages[];     // its control pages are written again as the sound changes
extern const uint32_t kHakenEditorPageCount;

void haken_editor_init(void);
void haken_editor_tick(void);                            // each loop: follow the instrument, read formulas
void haken_editor_undo(void);
void haken_editor_redo(void);
bool haken_editor_key(int key, int mods, int action);    // GLFW key; true if taken
bool haken_editor_char(unsigned int codepoint);          // typed text; true if taken

#ifdef __cplusplus
}
#endif

#endif // __HAKEN_EDITOR_H__
