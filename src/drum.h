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
#ifndef __DRUM_H__
#define __DRUM_H__

#include <stdbool.h>
#include <stdint.h>

#include "panel.h"
#include "template.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DRUM_PRESET_NAME    "Osmoser Drum"

// The drum editor's controls, numbered for the panel after the FM editor's. New ones go at the END.
enum {
    kDrumFirstControl = 192,
    kDrumTune         = kDrumFirstControl,
    kDrumSpread,
    kDrumInharm,
    kDrumDecay,
    kDrumTone,
    kDrumRing,
    kDrumBodyLevel,
    kDrumStrike,
    kDrumStrikeLength,
    kDrumStrikeTone,
    kDrumSweep,
    kDrumSweepTime,
    kDrumNoise,
    kDrumNoiseDecay,
    kDrumTouchLevel,
    kDrumTouchSensitivity,
    kDrumTouchCurve,
    kDrumPolyphony,
    kDrumPreGain,
    kDrumPostGain,
    kDrumVolume,
    kDrumControlEnd
};

extern const tTemplate  kDrumTemplate;
extern const tPanelPage kDrumPages[];
extern const uint32_t   kDrumPageCount;

#ifdef __cplusplus
}
#endif

#endif // __DRUM_H__
