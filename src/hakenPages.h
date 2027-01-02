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

#ifndef __HAKEN_PAGES_H__
#define __HAKEN_PAGES_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "panel.h"

#ifdef __cplusplus
extern "C" {
#endif

// The HAKEN mode's pages of controls: MASTER, CONVOLVER, PLAYING, MIDI and BANKS

#define HAKEN_PAGES_FIRST_ID    (256)   // after every template's

void haken_pages_init(tPanelPage * pages);                 // all of the mode's, by hakenShared.h's numbers
void haken_pages_tick(void);                               // each loop: the controls follow the sound
bool haken_pages_owns(uint32_t id);
void haken_pages_changed(uint32_t id, double normalized);
bool haken_pages_text(uint32_t id, double normalized, char * out, size_t size);
void haken_pages_show_bank(int bank);                      // 0 A, 1 B, 2 C

#ifdef __cplusplus
}
#endif

#endif // __HAKEN_PAGES_H__
