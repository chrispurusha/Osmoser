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
// Notes: Docs/code-notes/subtractive.c.md - "// notes §k" refers there.

#ifndef __SUBTRACTIVE_H__
#define __SUBTRACTIVE_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "panel.h"
#include "hakenMidi.h"
#include "template.h"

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
    kSubOsc1Voices,
    kSubOsc2Voices,
    kSubDetune,
    kSubMixNoise,
    kSubFilterSlope,
    kSubVibRate,
    kSubVibDepth,
    kSubVibAftertouch,
    kSubCutoffAftertouch,
    kSubCutoffKeyDepth,
    kSubGlide,
    kSubDelaySync,
    kSubDelayTime,
    kSubDelayFeedback,
    kSubDelayMix,
    kSubLfoShape,
    kSubLfoCutoff,
    kSubLfoPw,
    kSubKeyTrack,
    kSubReverbType,
    kSubReverbDecay,
    kSubReverbDamping,
    kSubReverbDarkness,
    kSubReverbDiffuse,
    kSubReverbPreDelay,
    kSubReverbHpf,
    kSubPolyphony,
    kSubAmpCurve,
    kSubFltCurve,
    kSubMonoPriority,
    kSubUnisonOn,
    kSubLfoOn,
    kSubCutoffModOn,
    kSubDelayOn,
    kSubOsc2On,
    kSubOsc3On,
    kSubOsc3Type,
    kSubOsc3Shape,
    kSubOsc3Octave,
    kSubOsc3Semi,
    kSubMixOsc3,
    kSubFilter2On,
    kSubFilter2Routing,
    kSubFilter2Type,
    kSubFilter2Slope,
    kSubFilter2Cutoff,
    kSubFilter2Resonance,
    kSubReverbOn,
    kSubTouchSensitivity,
    kSubTouchCurve,
    kSubOsc1Fine,
    kSubOsc2Fine,
    kSubOsc3Fine,
    kSubModCutoff,
    kSubModTarget,
    kSubControlCount
};

extern const tTemplate  kSubtractiveTemplate;   // what graphics.c drives it through
extern const tPanelPage kSubtractivePages[];
extern const uint32_t   kSubtractivePageCount;

void subtractive_send_template(void);                           // the whole layout, then every control's value
void subtractive_send_missing(const tHakenPreset * preset);
void subtractive_change_layout(const tHakenPreset * preset);    // a block switched: only what differs
void subtractive_send_values(void);                             // every non-structural value, as the panel has it     // after a read-back that did not match
void subtractive_changed(uint32_t id, double normalized);       // one control, live
bool subtractive_text(uint32_t id, double normalized, char * out, size_t size);
extern const tEnvValues kSubtractiveEnvValues;                  // notes §62: how the panel's envelopes read the dials
bool subtractive_matches(const tHakenPreset * preset);
bool subtractive_matches_intended(const tHakenPreset * preset); // the panel's layout, while ours is landing          // the edit buffer holds our layout
void subtractive_read_back(const tHakenPreset * preset);        // the panel from the configuration reply
void subtractive_read_back_formulas(const tHakenPreset * preset);
bool subtractive_formulas_complete(const tHakenPreset * preset);
void subtractive_tick(void);                                    // sends what was held back; call every loop

uint32_t subtractive_layout_formulas(uint8_t * out);            // every formula of the layout
uint32_t subtractive_formula_list(uint8_t * out);               // the formulas to request after a match
void subtractive_set_blocks(uint32_t mask);                     // a test aid: the On buttons from a mask
void subtractive_request_layout_change(void);                   // as an On button does
bool subtractive_take_layout_change(void);                      // a block was switched: send the template again
const char * subtractive_mismatch(void);                        // why the last subtractive_matches() said no

#ifdef __cplusplus
}
#endif

#endif // __SUBTRACTIVE_H__
