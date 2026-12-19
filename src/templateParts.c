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

#include <math.h>
#include <stdlib.h>
#include <time.h>

#include "templateParts.h"
#include "panel.h"
#include "hakenMidi.h"

#define COUNT(a)    (sizeof(a) / sizeof((a)[0]))

int32_t tp_step(double normalized, int32_t steps) {
    return (int32_t)lround(normalized * steps);
}

double tp_clamp01(double v) {
    return (v < 0.0) ? 0.0 : ((v > 1.0) ? 1.0 : v);
}

int tp_index_of(const uint8_t * ids, uint32_t count, uint8_t id) {
    for (uint32_t i = 0; i < count; i++) {
        if (ids[i] == id) {
            return (int)i;
        }
    }

    return -1;
}

void tp_set_choice(uint32_t id, int index, int32_t steps) {
    if (index >= 0) {
        panel_set_value(id, (double)index / steps);
    }
}

// notes §2: glide is a pitch formula's interpolation, from the instrument's default up
uint8_t tp_glide_interp(double v) {
    return (uint8_t)lround(GLIDE_INTERP_MIN + (v * (100 - GLIDE_INTERP_MIN)));
}

void tp_pitch_formula(tHakenMessage * m, uint8_t formula, uint8_t anc1Val, uint32_t ratioMacro, uint8_t interp) {   // ratioMacro 0: the key alone
    const tHakenPoke pokes[] = {
        {kIdFormOp,          0}, {kIdSgW,          0}, {kIdHeightW,          0}, {kIdScaleW,                                                               0},
        {kIdTransX,  TRANS_KHZ}, {kIdMultX,  MULT_1 }, {kIdZeroX,   PITCH_ZERO},
        {kIdNegBegX,         0}, {kIdVBegX,        0}, {kIdNegEndX,          0}, {kIdVEndX,   HEIGHT_ONE                                                    },
        {kIdAncOp,   ANC_MUL  }, {kIdAncVal, anc1Val}, {kIdAncOp2,  ANC_MUL   }, {kIdAncVal2, (uint8_t)((ratioMacro != 0) ? ANC_MACRO(ratioMacro) : anc1Val)},
        {kIdInterp,  interp   },
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// W is a height times a macro; X, Y and Z are left out
void tp_macro_formula(tHakenMessage * m, uint8_t formula, uint8_t multiplier, uint32_t macro) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,           0}, {kIdSgW,                            0}, {kIdMultW,   multiplier},
        {kIdScaleW, SCALE_MACRO}, {kIdSWMacr, HAKEN_MACRO_SELECT(macro)}, {kIdHeightW, HEIGHT_ONE},
        {kIdVBegX,            0}, {kIdVEndX,                          0},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// a constant W (height x multiplier x a macro) and two ancillary operations; interpolation left alone
void tp_scaled_formula(tHakenMessage * m, uint8_t formula, tScaledFormula f) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,                                           0}, {kIdSgW,                                                               0}, {kIdMultW,  f.multW },
        {kIdScaleW, (uint8_t)((f.macro != 0) ? SCALE_MACRO : 0)}, {kIdSWMacr,  (uint8_t)((f.macro != 0) ? HAKEN_MACRO_SELECT(f.macro) : 0)},
        {kIdNegW,   f.negW                                     }, {kIdHeightW, f.height                                                   },
        {kIdVBegX,                                            0}, {kIdVEndX,                                                             0},
        {kIdAncOp,  f.ancOp                                    }, {kIdAncVal,  f.ancVal                                                   }, {kIdAncOp2, f.ancOp2},{kIdAncVal2, f.ancVal2},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// notes §4: a stage's time, exponential on the dial, and the SG rate that takes that long, as a macro
double tp_env_time_s(double normalized) {
    return TIME_MIN_S * pow(TIME_MAX_S / TIME_MIN_S, normalized);
}

double tp_rate_macro(double normalized) {
    return (1.0 / tp_env_time_s(normalized)) / RATE_MAX_HZ;
}

// notes §5: persistence's time constant, measured on the Osmose (findings 2026-11-23), ln tau between the points
double tp_release_t60_s(int32_t persistence) {
    static const double kPersist[] = {0.0, 10.0, 30.0, 50.0, 70.0, 85.0, 95.0, 100.0};
    static const double kTau[]     = {0.001, 0.005, 0.1127, 0.375, 1.164, 2.97, 6.59, 9.9};
    const uint32_t      last       = COUNT(kPersist) - 1;
    uint32_t            i          = 0;

    while ((i < (last - 1)) && (persistence > kPersist[i + 1])) {
        i++;
    }
    double              f          = (persistence - kPersist[i]) / (kPersist[i + 1] - kPersist[i]);
    double              tau        = exp(log(kTau[i]) + (f * (log(kTau[i + 1]) - log(kTau[i]))));

    return tau * log(1000.0);   // -60 dB is e^-6.91
}

static uint8_t env_height(uint8_t height) {
    if (height == HEIGHT_MINUS_ONE) {
        return 0;
    }
    return (height != 0) ? height : HEIGHT_ONE;
}

void tp_env_formula(tHakenMessage * m, uint8_t formula, tEnvFormula f) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,                                                           0}, {kIdShapeW,    f.shapeW                                                             }, {kIdSgW,    f.sgW   }, {kIdMultW,   f.multW  },
        {kIdScaleW,   (uint8_t)((f.scaleMacro != 0) ? SCALE_MACRO : 0)         }, {kIdSWMacr,    (uint8_t)((f.scaleMacro != 0) ? HAKEN_MACRO_SELECT(f.scaleMacro) : 0)},
        {kIdNegW,     f.negW                                                   }, {kIdHeightW,   env_height(f.height)                                                 }, {kIdVBegX,         0}, {kIdVEndX,           0},
        {kIdAncOp,    f.ancOp                                                  }, {kIdAncVal,    f.ancVal                                                             }, {kIdAncOp2, f.ancOp2}, {kIdAncVal2, f.ancVal2},
        {kIdInterp,   f.interp                                                 }, // notes §3: the default 40 lagged a 10 ms attack by about as much again
        {kIdPersist,  f.persist                                                },
        {kIdBlend,    (uint8_t)((f.blendMacro != 0) ? BLEND_MACRO : 0)         }, {kIdBlMacForm, (uint8_t)((f.blendMacro != 0) ? HAKEN_MACRO_SELECT(f.blendMacro) : 0)},
        {kIdHeightW2, (uint8_t)((f.blendMacro != 0) ? env_height(f.height) : 0)}, {kIdPersist2,  (uint8_t)((f.blendMacro != 0) ? RELEASE_PERSIST_MAX : 0)             },
        {kIdInterp2,                                                          0},
    };

    tHakenPoke       all[COUNT(pokes) + 20];
    uint32_t         n       = 0;

    for (uint32_t i = 0; i < COUNT(pokes); i++) {
        all[n++] = pokes[i];
    }

    if (f.modInputs) {
        const tHakenPoke mod[] = {
            {kIdFormOp, FORM_W_TIMES_SUM}, {kIdYMacr, f.yMacro  }, {kIdTransY, TRANS_LINEAR}, {kIdMultY,  MULT_1      }, {kIdHBegY,      0}, {kIdHEndY, 12},
            {kIdVBegY,                 0}, {kIdVEndY, HEIGHT_ONE}, {kIdZMacr,  f.zMacro    }, {kIdTransZ, TRANS_LINEAR}, {kIdMultZ, MULT_1}, {kIdHBegZ,  0},{kIdHEndZ, 12},
            {kIdVBegZ,                 0}, {kIdVEndZ, HEIGHT_ONE},
        };

        for (uint32_t i = 0; i < COUNT(mod); i++) {   // later overrides win in haken_formula()
            all[n++] = mod[i];
        }
    }
    haken_formula(m, formula, all, n);
}

double tp_time_from_rate_macro(double macro) {
    double seconds = (macro > 0.0) ? (1.0 / (macro * RATE_MAX_HZ)) : TIME_MAX_S;

    return tp_clamp01(log(seconds / TIME_MIN_S) / log(TIME_MAX_S / TIME_MIN_S));
}

// notes §6: gate x ((1 - t) + t x Z^2), Z the Osmose key's depth (0 at the top, 1 halfway down)
const uint8_t kTpTouchCurveIds[3] = {2, 0, 3};   // SOFT, LINEAR, HARD: yzSquared, yzLinear, yzSqRoot

uint8_t tp_touch_floor(double level) {
    return (uint8_t)lround((1.0 - level) * 100.0);
}

// notes §6: Z reaches full at HEndZ twelfths of its range - 12 (the aftertouch point) down to 3
uint8_t tp_touch_end(double sensitivity) {
    return (uint8_t)(12 - tp_step(sensitivity, 9));
}

uint8_t tp_touch_curve(double curve) {
    return kTpTouchCurveIds[tp_step(curve, 2)];
}

void tp_amp_gate_formula(tHakenMessage * m, uint8_t formula, double level, double sensitivity, double curve, uint8_t interp) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,  FORM_W_TIMES_SUM     }, {kIdSgW,     SG_GATED                 }, {kIdMultW,   MULT_1}, {kIdHeightW, HEIGHT_ONE           }, {kIdScaleW, 0},
        {kIdVBegX,                       0}, {kIdVEndX,                           0},
        {kIdTransZ,  tp_touch_curve(curve)}, {kIdMultZ,   MULT_1                   }, {kIdNegBegZ,      0}, {kIdVBegZ,   tp_touch_floor(level)},
        {kIdHBegZ,                       0}, {kIdHEndZ,   tp_touch_end(sensitivity)},
        {kIdNegEndZ,                     0}, {kIdVEndZ,   HEIGHT_ONE               },
        {kIdInterp,  interp               }, {kIdPersist,                         0},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// notes §7: a persistence or gate edit selects its formula, and the instrument answers each selection with the
// whole formula, so a drag sends the latest value at most every HELD_GAP_S
#define HELD_GAP_S    (0.04)

typedef struct {
    bool    held;
    uint8_t value;
    double  sentAt;
} tHeldPoke;

static const uint8_t kHeldIds[eTpHeldKinds] = {63, 58, 61, 62, 48};   // idPersist, idVBegZ, idHEndZ, idTransZ, idInterp
static tHeldPoke     gHeld[HAKEN_FORMULAS][eTpHeldKinds];

static double now_s(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}

void tp_hold_poke(uint8_t formula, int kind, uint8_t value) {
    if ((formula < HAKEN_FORMULAS) && (kind >= 0) && (kind < eTpHeldKinds)) {
        gHeld[formula][kind].held  = true;
        gHeld[formula][kind].value = value;
    }
}

void tp_send_held(void) {
    double now = now_s();

    for (uint8_t f = 0; f < HAKEN_FORMULAS; f++) {
        for (int k = 0; k < eTpHeldKinds; k++) {
            tHeldPoke * h = &gHeld[f][k];

            if (h->held && ((now - h->sentAt) >= HELD_GAP_S)) {
                tHakenMessage m;

                haken_message_clear(&m);
                haken_formula_poke(&m, f, kHeldIds[k], h->value);
                haken_midi_send(&m);
                h->held   = false;
                h->sentAt = now;
            }
        }
    }
}
