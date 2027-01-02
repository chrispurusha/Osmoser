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

#ifndef __HAKEN_PRESETS_H__
#define __HAKEN_PRESETS_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "panel.h"

#ifdef __cplusplus
extern "C" {
#endif

// The HAKEN mode's PRESETS page: the instrument's presets, and the name, macro names and tags of the sound being edited

void haken_presets_init(tPanelPage * page);
void haken_presets_tick(void);
bool haken_presets_key(int key, int mods);              // true while a name is being typed
bool haken_presets_char(unsigned int codepoint);
bool haken_presets_scroll(double rows);

#ifdef __cplusplus
}
#endif

#endif // __HAKEN_PRESETS_H__
