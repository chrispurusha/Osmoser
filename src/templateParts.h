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
// Notes: Docs/code-notes/templateParts.c.md - "// notes §k" refers there.

#ifndef __TEMPLATE_PARTS_H__
#define __TEMPLATE_PARTS_H__

#include <stdbool.h>
#include <stdint.h>

#include "hakenProtocol.h"

#ifdef __cplusplus
extern "C" {
#endif

// What the template editors (subtractive.c, fm.c) build their formulas from - notes §1

// Formula pokes (HakenMidi.h s_Form_Poke ids)
enum {
    kIdMultX     = 1,
    kIdNegBegX   = 15,
    kIdNegEndX   = 17,
    kIdXMacr     = 27,
    kIdFormOp    = 38,
    kIdSgW       = 40,
    kIdMultW     = 41,
    kIdHeightW   = 42,
    kIdZeroX     = 44,
    kIdVBegX     = 45,
    kIdVEndX     = 46,
    kIdScaleW    = 66,
    kIdSWMacr    = 67,
    kIdTransX    = 85,
    kIdShapeW    = 50,
    kIdAncOp     = 56,
    kIdAncVal    = 57,
    kIdPersist   = 63,
    kIdInterp    = 48,
    kIdNegW      = 13,
    kIdMultZ     = 3,
    kIdNegBegZ   = 23,
    kIdNegEndZ   = 25,
    kIdVBegZ     = 58,
    kIdVEndZ     = 59,
    kIdTransZ    = 62,
    kIdMultY     = 2,
    kIdVBegY     = 51,
    kIdVEndY     = 52,
    kIdHBegY     = 53,
    kIdHEndY     = 54,
    kIdTransY    = 55,
    kIdHBegZ     = 60,
    kIdZMacr     = 29,
    kIdYMacr     = 28,
    kIdHEndZ     = 61,
    kIdBlend     = 39,
    kIdBlMacForm = 68,
    kIdHeightW2  = 73,
    kIdPersist2  = 81,
    kIdInterp2   = 82,
    kIdAncOp2    = 100,
    kIdAncVal2   = 101,
};

// HakenMidi.h's values for the ids above
#define SG_GATED            (1)
#define SG_FIRST            (2)             // wSg1; SG n is wSg1 + n - 1
#define SHAPE_RAMP_UP       (0)
#define SHAPE_RAMP_DOWN     (1)
#define SHAPE_PULSE_END     (3)
#define SHAPE_SINE          (11)            // -1..1
#define TRANS_LINEAR        (0)
#define ANC_MUL             (0)
#define ANC_ADD             (4)
#define ANC_SUB             (5)
#define ANC_DIV             (3)
#define ANC_TWO             (5)                                                                                       // a2p0
#define ANC_POW             (6)
#define ANC_CLOCK           (126)                                                                                     // aTimeCk: MIDI clock, 1.0 at 120 BPM
#define ANC_QUARTER         (1)                                                                                       // a0p25
#define ANC_HALF            (2)                                                                                       // a0p5
#define ANC_ONE             (3)                                                                                       // a1p0
#define ANC_NONE            ANC_MUL, 3                                                                                // multiply by 1.0: the base record's identity
#define FORM_W_TIMES_SUM    (1)                                                                                       // fWMul: W x (X + Y + Z)
#define TRANS_SQUARED       (2)                                                                                       // yzSquared
#define ANC_FORMULA(f)    (((f) <= 22) ? (10 + (f) - 1) : (32 + (f) - 23))                                            // aA..aV, aA_..aV_
#define ANC_MACRO(m)      (60 + (m) - 7)                                                                              // aM7..
#define OPT_ADD(f)        (uint8_t)(((f) != 0) ? ANC_ADD : ANC_MUL), (uint8_t)(((f) != 0) ? ANC_FORMULA(f) : ANC_ONE) // + f, if in the layout
#define OPT_MUL(f)        ANC_MUL, (uint8_t)(((f) != 0) ? ANC_FORMULA(f) : ANC_ONE)

#define MULT_0P1               (2)
#define MULT_1                 (3)
#define MULT_10                (4)
#define MULT_100               (5)
#define MULT_1000              (6)
#define HEIGHT_ONE             (100)        // 1.00 in 0.01 steps
#define HEIGHT_HALF            (50)
#define HEIGHT_MINUS_ONE       (128)        // notes §3: with NegW, 0 is -1.00; 128 stands for that 0 here
#define TRANS_KHZ              (1)
#define SCALE_MACRO            (1)
#define SCALE_DIV_POLY         (6)          // wDivPoly: 1 / this DSP's polyphony
#define BLEND_MACRO            (3)          // psMacro: blend primary to secondary by a macro
#define PITCH_ZERO             (12)         // notes §2: below every key; 48 semitones under middle C, x16
#define HAKEN_SG_CONTINUOUS    (0)          // idSgTyp contCycle

#define GLIDE_INTERP_MIN       (40)         // the instrument's default interpolation
#define TIME_MIN_S             (0.01)       // notes §4: an SG at W x100 x a macro of at most 1 runs at 100 Hz at most
#define TIME_MAX_S             (10.0)
#define RATE_MAX_HZ            (100.0)
#define PERSIST_STEPS          (100)
#define RELEASE_PERSIST_MAX    (95)         // notes §5: 100 never lets a note go

int32_t tp_step(double normalized, int32_t steps);
double tp_clamp01(double v);
int tp_index_of(const uint8_t * ids, uint32_t count, uint8_t id);
void tp_set_choice(uint32_t id, int index, int32_t steps);   // the panel control, if index >= 0

uint8_t tp_glide_interp(double v);
// notes §2: the key's pitch in kHz (16 x, from a zero point below the keyboard) x anc1Val x the ratio macro
void tp_pitch_formula(tHakenMessage * m, uint8_t formula, uint8_t anc1Val, uint32_t ratioMacro, uint8_t interp);
void tp_macro_formula(tHakenMessage * m, uint8_t formula, uint8_t multiplier, uint32_t macro);

typedef struct {
    uint8_t multW, negW, height, macro;
    uint8_t ancOp, ancVal, ancOp2, ancVal2;
} tScaledFormula;

void tp_scaled_formula(tHakenMessage * m, uint8_t formula, tScaledFormula f);

// notes §4, §5: envelope times and releases
double tp_env_time_s(double normalized);
double tp_rate_macro(double normalized);
double tp_release_t60_s(int32_t persistence);

// notes §3: a constant W - gate or SG shape - and up to two ancillary operations
typedef struct {
    uint8_t sgW, shapeW, multW;
    uint8_t ancOp, ancVal, ancOp2, ancVal2;
    uint8_t scaleMacro;                 // 0 for none
    uint8_t negW;                       // with it, the height is read as height / 100 - 1
    uint8_t height;                     // 0 means 1.00 (HEIGHT_ONE)
    uint8_t persist;                    // persistence: the release, on the attack formulas
    uint8_t blendMacro;                 // 0, or the macro blending persistence 0 -> RELEASE_PERSIST_MAX
    uint8_t modInputs;                  // W x (Y + Z), Y and Z replaced by the macros below
    uint8_t interp;                     // 0 except on an amplifier
    uint8_t yMacro, zMacro;             // with modInputs
} tEnvFormula;

void tp_env_formula(tHakenMessage * m, uint8_t formula, tEnvFormula f);

double tp_time_from_rate_macro(double macro);   // the dial for a stage's rate macro

// notes §6: the key's depth on an amplifier's gate - level, sensitivity, curve
extern const uint8_t kTpTouchCurveIds[3];
uint8_t tp_touch_floor(double level);
uint8_t tp_touch_end(double sensitivity);
uint8_t tp_touch_curve(double curve);
void tp_amp_gate_formula(tHakenMessage * m, uint8_t formula, double level, double sensitivity, double curve, uint8_t interp);

// notes §7: formula edits held back, so a drag sends its latest value at most every 40 ms
enum {
    eTpHeldPersist = 0,
    eTpHeldTouch,
    eTpHeldTouchEnd,
    eTpHeldTouchCurve,
    eTpHeldInterp,
    eTpHeldKinds
};

void tp_hold_poke(uint8_t formula, int kind, uint8_t value);
void tp_send_held(void);   // every loop

#ifdef __cplusplus
}
#endif

#endif // __TEMPLATE_PARTS_H__
