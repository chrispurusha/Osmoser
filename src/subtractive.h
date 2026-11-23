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

#ifndef __SUBTRACTIVE_H__
#define __SUBTRACTIVE_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "panel.h"
#include "hakenMidi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SUBTRACTIVE_PRESET_NAME    "Osmoser Subtractive"

// The subtractive editor's controls, numbered for the panel. New ones go at the END.
enum {
    kSubOsc1Type = 0,
    kSubOsc1Shape,
    kSubOsc1Octave,
    kSubOsc2Type,
    kSubOsc2Shape,
    kSubOsc2Octave,
    kSubOsc2Semi,
    kSubMixOsc1,
    kSubMixOsc2,
    kSubFilterType,
    kSubFilterCutoff,
    kSubFilterResonance,
    kSubPreGain,
    kSubPostGain,
    kSubReverbMix,
    kSubAmpAttack,
    kSubAmpDecay,
    kSubAmpSustain,
    kSubAmpRelease,
    kSubFltAttack,
    kSubFltDecay,
    kSubFltSustain,
    kSubFltRelease,
    kSubFltAmount,
    kSubVolume,
    kSubTouchLevel,
    kSubPlayMode,
    kSubMonoMode,
    kSubControlCount
};

extern const tPanelPage kSubtractivePages[];
extern const uint32_t   kSubtractivePageCount;

void subtractive_send_template(void);                           // the whole layout, then every control's value
void subtractive_changed(uint32_t id, double normalized);       // one control, live
bool subtractive_text(uint32_t id, double normalized, char * out, size_t size);
bool subtractive_matches(const tHakenPreset * preset);          // the edit buffer holds our layout
void subtractive_read_back(const tHakenPreset * preset);        // the panel from the configuration reply
void subtractive_read_back_formulas(const tHakenPreset * preset);
bool subtractive_formulas_complete(const tHakenPreset * preset);
void subtractive_tick(void);                                    // sends what was held back; call every loop

extern const uint8_t    kSubtractiveFormulas[];                 // to request after a match
extern const uint32_t   kSubtractiveFormulaCount;

#ifdef __cplusplus
}
#endif

#endif // __SUBTRACTIVE_H__
