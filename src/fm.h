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

#ifndef __FM_H__
#define __FM_H__

#include <stdbool.h>
#include <stdint.h>

#include "panel.h"
#include "template.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FM_PRESET_NAME    "Osmoser FM"
#define FM_OPERATORS      (4)

// The FM editor's controls, numbered for the panel after the subtractive editor's. New ones go at the END.
enum {
    kFmFirstControl = 128,
    kFmOp1Ratio     = kFmFirstControl,   // operator k's four: kFmOp1Ratio + 4 (k - 1) + field
    kFmOp1Fine,
    kFmOp1Level,
    kFmOp1Bright,
    kFmOp4Bright    = kFmOp1Ratio + (4 * FM_OPERATORS) - 1,
    kFmAlgorithm,
    kFmFeedback,
    kFmIndex,
    kFmMod,
    kFmAmpAttack,
    kFmAmpDecay,
    kFmAmpSustain,
    kFmAmpRelease,
    kFmAmpCurve,
    kFmModAttack,
    kFmModDecay,
    kFmModSustain,
    kFmModRelease,
    kFmEnvAmount,
    kFmModCurve,
    kFmTouchLevel,
    kFmTouchSensitivity,
    kFmTouchCurve,
    kFmPlayMode,
    kFmMonoMode,
    kFmMonoPriority,
    kFmPolyphony,
    kFmGlide,
    kFmPreGain,
    kFmPostGain,
    kFmVolume,
    kFmControlEnd
};

enum {
    kFmRatio = 0,
    kFmFine,
    kFmLevel,
    kFmBright,
};

#define FM_OP_CONTROL(op, field)    ((uint32_t)(kFmOp1Ratio + (4 * ((op) - 1)) + (field)))

extern const tTemplate  kFmTemplate;
extern const tPanelPage kFmPages[];
extern const uint32_t   kFmPageCount;

void fm_set_algorithm(uint32_t algorithm);   // a test aid: as the panel's Algorithm does

#ifdef __cplusplus
}
#endif

#endif // __FM_H__
