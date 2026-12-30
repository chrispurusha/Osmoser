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

#ifndef __TEMPLATE_H__
#define __TEMPLATE_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hakenMidi.h"
#include "envelopeView.h"

#ifdef __cplusplus
extern "C" {
#endif

// A template editor: a layout Osmoser writes into the edit buffer and a panel that edits it (design 6, 10).
// graphics.c sends, recognises and checks whichever one the edit buffer holds through this.
typedef struct {
    const char * name;                                           // "subtractive"
    const char * article;                                        // "a" or "an", before the name
    uint32_t     firstControl, controlCount;                     // its panel ids
    void (*sendTemplate)(void);                                  // the whole layout, then every control's value
    void (*sendMissing)(const tHakenPreset * preset);            // after a read-back that did not match
    void (*changeLayout)(const tHakenPreset * preset);           // a structural switch: only what differs
    void (*sendValues)(void);                                    // every non-structural value, as the panel has it
    bool (*matches)(const tHakenPreset * preset);                // the edit buffer holds this layout
    bool (*matchesIntended)(const tHakenPreset * preset);        // the panel's layout, while ours is landing
    const char * (*mismatch)(void);                              // why the last match said no
    void (*readBack)(const tHakenPreset * preset);               // the panel from the configuration reply
    void (*readBackFormulas)(const tHakenPreset * preset);
    bool (*formulasComplete)(const tHakenPreset * preset);
    uint32_t (*layoutFormulas)(uint8_t * out);                   // every formula of the layout
    uint32_t (*formulaList)(uint8_t * out);                      // the formulas to request after a match
    bool (*takeLayoutChange)(void);                              // a structural switch is waiting
    void (*tick)(void);                                          // every loop
    void (*silent)(double seconds);                              // every loop while it is held and nothing sounds; may be NULL - fm.c notes §9
    void (*changed)(uint32_t id, double normalized);             // one control, live
    bool (*text)(uint32_t id, double normalized, char * out, size_t size);
    const tEnvValues * envelope;                                 // how its envelopes read their dials
} tTemplate;

#ifdef __cplusplus
}
#endif

#endif // __TEMPLATE_H__
