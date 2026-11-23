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

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#include "subtractive.h"
#include "hakenProtocol.h"
#include "hakenMidi.h"
#include "synthlibDefs.h"

#define COUNT(a)    (sizeof(a) / sizeof((a)[0]))

// notes §1: which bank, formula and macro each part of the layout uses
#define BANK_OSC1                (1)
#define BANK_OSC2                (2)
#define BANK_FILTER              (3)

#define FORM_OSC1_PITCH          (1)  // A
#define FORM_OSC2_PITCH          (2)  // B
#define FORM_OSC1_SHAPE          (3)  // C
#define FORM_OSC2_SHAPE          (4)  // D
#define FORM_OSC1_LEVEL          (5)  // E
#define FORM_OSC2_LEVEL          (6)  // F
#define FORM_CUTOFF              (7)  // G
#define FORM_BANDWIDTH           (8)  // H
#define FORM_AMP_ATTACK_RATE     (9)  // I: SG1 frequency
#define FORM_AMP_DECAY_RATE      (10) // J: SG2 frequency
#define FORM_TRIGGER             (11) // K: the gate, the attack SGs' trigger
#define FORM_AMP_DECAY_START     (25) // C': SG2's trigger (notes §23: after U and V)
#define FORM_AMP_ATTACK          (13) // M: SG1 ramp up x gate
#define FORM_AMP                 (14) // N: the amplifier, its persistence the release
#define FORM_FLT_ATTACK_RATE     (15) // O: SG3 frequency
#define FORM_FLT_DECAY_RATE      (16) // P: SG4 frequency
#define FORM_FLT_DECAY_START     (26) // D': SG4's trigger
#define FORM_FLT_ATTACK          (18) // R: SG3 ramp up x10 x gate
#define FORM_FLT_ENV             (19) // S: the filter envelope in kHz, added to the cutoff
#define FORM_AMP_GATE            (20) // T: the gate, its persistence the amp release
#define FORM_HALF_GATE           (21) // U: 0.5 while a key is down
#define FORM_AMP_ENDED           (22) // V: SG1 pulse at end
#define FORM_FLT_ENDED           (23) // A': SG3 pulse at end
#define FORM_FLT_GATE            (24) // B': the gate

#define MACRO_OSC1_SHAPE         (7)  // m7
#define MACRO_OSC2_SHAPE         (8)
#define MACRO_OSC1_LEVEL         (9)
#define MACRO_OSC2_LEVEL         (10)
#define MACRO_CUTOFF             (11)
#define MACRO_BANDWIDTH          (12)
#define MACRO_AMP_ATTACK         (13) // a rate over RATE_MAX_HZ
#define MACRO_AMP_DECAY          (14)
#define MACRO_AMP_DECAY_DEPTH    (15) // 1 - sustain
#define MACRO_AMP_UNUSED         (16) // was the sustain, before notes §16
#define MACRO_FLT_ATTACK         (17)
#define MACRO_FLT_DECAY          (18)
#define MACRO_FLT_DECAY_DEPTH    (19) // (1 - sustain) x amount
#define MACRO_FLT_AMOUNT         (20) // the amount itself
#define MACRO_OSC1_RATIO         (21) // 2^(transpose/12) / 4
#define MACRO_OSC2_RATIO         (22)

#define SG_AMP_ATTACK            (1)
#define SG_AMP_DECAY             (2)
#define SG_FLT_ATTACK            (3)
#define SG_FLT_DECAY             (4)
#define TIME_MIN_S               (0.01) // notes §8: an SG at W x100 x a macro of at most 1 runs at 100 Hz at most
#define TIME_MAX_S               (10.0)
#define RATE_MAX_HZ              (100.0)
#define PERSIST_STEPS            (100)

#define PERSIST_GAP_S            (0.04)
#define MAT_POKE_POLY            (39)
#define MAT_POKE_MONO_FUNC       (46)
#define MAT_POKE_EXPANDABLE      (11) // idOkExpPoly
#define DEFAULT_POLYPHONY        (4)

#define CC_POST                  (18) // HakenMidi.h ch1 Post
#define CC_RECI_MIX              (24) // ReciMix
#define CC_PRE                   (26) // Pre
#define CC_VOLUME                (7)  // Vol: not in the configuration reply, so never read back

#define CUTOFF_MIN_HZ            (20.0)
#define CUTOFF_MAX_HZ            (10000.0) // notes §2: W x10 x a macro at most 1
#define OCTAVE_STEPS             (4)       // -2..+2
#define SEMI_STEPS               (24)      // -12..+12
#define SAW_SHAPE                (0.8)     // integrated DSF at S 0.8 is a sawtooth (User's Guide 6.2.1)

// Formula pokes (HakenMidi.h s_Form_Poke ids)
enum {
    kIdMultX   = 1,
    kIdNegBegX = 15,
    kIdNegEndX = 17,
    kIdXMacr   = 27,
    kIdFormOp  = 38,
    kIdSgW     = 40,
    kIdMultW   = 41,
    kIdHeightW = 42,
    kIdZeroX   = 44,
    kIdVBegX   = 45,
    kIdVEndX   = 46,
    kIdScaleW  = 66,
    kIdSWMacr  = 67,
    kIdTransX  = 85,
    kIdShapeW  = 50,
    kIdAncOp   = 56,
    kIdAncVal  = 57,
    kIdPersist = 63,
    kIdInterp  = 48,
    kIdNegW    = 13,
    kIdMultZ   = 3,
    kIdNegBegZ = 23,
    kIdNegEndZ = 25,
    kIdVBegZ   = 58,
    kIdVEndZ   = 59,
    kIdTransZ  = 62,
    kIdAncOp2  = 100,
    kIdAncVal2 = 101,
};

// HakenMidi.h's values for the ids above
#define SG_GATED            (1)
#define SG_FIRST            (2)           // wSg1; SG n is wSg1 + n - 1
#define SHAPE_RAMP_UP       (0)
#define SHAPE_RAMP_DOWN     (1)
#define SHAPE_PULSE_END     (3)
#define ANC_MUL             (0)
#define ANC_ADD             (4)
#define ANC_SUB             (5)
#define ANC_QUARTER         (1)                                            // a0p25
#define ANC_HALF            (2)                                            // a0p5
#define ANC_ONE             (3)                                            // a1p0
#define FORM_W_TIMES_SUM    (1)                                            // fWMul: W x (X + Y + Z)
#define TRANS_SQUARED       (2)                                            // yzSquared
#define ANC_FORMULA(f)    (((f) <= 22) ? (10 + (f) - 1) : (32 + (f) - 23)) // aA..aV, aA_..aV_
#define ANC_MACRO(m)      (60 + (m) - 7)                                   // aM7..

#define MULT_1              (3)
#define MULT_10             (4)
#define MULT_100            (5)
#define HEIGHT_ONE          (100)      // 1.00 in 0.01 steps
#define HEIGHT_HALF         (50)
#define HEIGHT_MINUS_ONE    (128)      // notes §17: with NegW, 0 is -1.00; 128 stands for that 0 here
#define TRANS_KHZ           (1)
#define SCALE_MACRO         (1)
#define PITCH_ZERO          (12)      // notes §4: below every key; 48 semitones under middle C, x16

static const char *const   kOscTypes[]           = {"DSF", "INT DSF", "7 SAWS", "NOISE"};
static const uint8_t       kOscTypeIds[]         = {kHakenOscDsf, kHakenOscIntDsf, kHakenOscPhaseGen, kHakenOscNoise};
static const char *const   kOctaves[]            = {"-2", "-1", "0", "+1", "+2"};
static const char *const   kFilterTypes[]        = {"LP 12", "HP 12", "BP", "NOTCH", "LP SHELF", "HP SHELF", "LP 6", "HP 6"};
static const uint8_t       kFilterIds[]          = {
    kHakenFilLowPass, kHakenFilHighPass, kHakenFilBandPass, kHakenFilNotch, kHakenFilLowShelf, kHakenFilHighShelf, kHakenFilLowPass1, kHakenFilHighPass1
};

static const tPanelControl kOsc1[]               = {
    {kSubOsc1Type,   "Type",   ePanelChoice, COUNT(kOscTypes) - 1, kOscTypes, 1.0 / 3.0},
    {kSubOsc1Shape,  "Shape",  ePanelDial,                    100, NULL,      SAW_SHAPE},
    {kSubOsc1Octave, "Octave", ePanelChoice, OCTAVE_STEPS,         kOctaves,        0.5},
};

static const tPanelControl kOsc2[]               = {
    {kSubOsc2Type,   "Type",   ePanelChoice, COUNT(kOscTypes) - 1, kOscTypes, 1.0 / 3.0},
    {kSubOsc2Shape,  "Shape",  ePanelDial,                    100, NULL,      SAW_SHAPE},
    {kSubOsc2Octave, "Octave", ePanelChoice, OCTAVE_STEPS,         kOctaves,        0.5},
    {kSubOsc2Semi,   "Semi",   ePanelDial,   SEMI_STEPS,           NULL,            0.5},
};

static const tPanelControl kMixer[]              = {
    {kSubMixOsc1, "Osc 1", ePanelDial, 100, NULL, 0.8},
    {kSubMixOsc2, "Osc 2", ePanelDial, 100, NULL, 0.0},
};

static const tPanelControl kFilter[]             = {
    {kSubFilterType,      "Type",      ePanelChoice, COUNT(kFilterTypes) - 1, kFilterTypes,  0.0},
    {kSubFilterCutoff,    "Cutoff",    ePanelDial,                      1000, NULL,         0.75},
    {kSubFilterResonance, "Resonance", ePanelDial,                       100, NULL,          0.2},
    {kSubFltAmount,       "Env Amt",   ePanelDial,                       100, NULL,          0.0},   // also on ENV
};

// notes §7: the preset's own output controls on channel 1 (Overlay Guide §6.1.7), raw 0..127
// notes §21: polyphony 1 with a mono function (s_Mat_Poke idPoly 39, idMonoFunc 46)
static const char *const   kPlayModes[]          = {"POLY", "MONO"};
static const char *const   kMonoModes[]          = {"LEGATO", "RETRIG", "RETRIG LIFT"};
static const uint8_t       kMonoFuncIds[]        = {3, 4, 5}; // MonoLegatoT, MonoRetrigT, MonoRetrigTL: the most recent key

static const tPanelControl kPlay[]               = {
    {kSubPlayMode, "Mode", ePanelChoice, COUNT(kPlayModes) - 1, kPlayModes, 0.0},
    {kSubMonoMode, "Mono", ePanelChoice, COUNT(kMonoModes) - 1, kMonoModes, 0.0},
};

static const tPanelControl kOutput[]             = {
    {kSubPreGain,   "Pre",    ePanelDial, 127, NULL, 53.0 / 127.0},
    {kSubPostGain,  "Post",   ePanelDial, 127, NULL, 52.0 / 127.0},
    {kSubReverbMix, "Reverb", ePanelDial, 127, NULL,          0.0},
    {kSubVolume,    "Volume", ePanelDial, 127, NULL,          1.0},   // notes §19: last, as on every Alike
};

static const tPanelControl kAmpEnv[]             = {
    {kSubAmpAttack,  "Attack",  ePanelDial,          1000, NULL, 0.05},
    {kSubAmpDecay,   "Decay",   ePanelDial,          1000, NULL,  0.5},
    {kSubAmpSustain, "Sustain", ePanelDial,           100, NULL,  0.7},
    {kSubAmpRelease, "Release", ePanelDial, PERSIST_STEPS, NULL,  0.3},
};

static const tPanelControl kFltEnv[]             = {
    {kSubFltAttack,  "Attack",  ePanelDial,          1000, NULL, 0.05},
    {kSubFltDecay,   "Decay",   ePanelDial,          1000, NULL,  0.4},
    {kSubFltSustain, "Sustain", ePanelDial,           100, NULL,  0.3},
    {kSubFltRelease, "Release", ePanelDial, PERSIST_STEPS, NULL,  0.3},
    {kSubFltAmount,  "Amount",  ePanelDial,           100, NULL,  0.0},
};

static const tPanelSection kOscSections[]        = {
    {"OSC 1", {0.95, 0.55, 0.25}, kOsc1,  COUNT(kOsc1) },
    {"OSC 2", {0.95, 0.75, 0.30}, kOsc2,  COUNT(kOsc2) },
    {"MIXER", {0.55, 0.80, 0.85}, kMixer, COUNT(kMixer)},
};

static const tPanelSection kFilterSections[]     = {
    {"FILTER", {0.90, 0.55, 0.20}, kFilter, COUNT(kFilter)},
};

static const tPanelControl kTouch[]              = {
    {kSubTouchLevel, "Level", ePanelDial, 100, NULL, 1.0},
};

static const tPanelSection kEnvSections[]        = {
    {"AMP ENV",    {0.85, 0.75, 0.25}, kAmpEnv, COUNT(kAmpEnv)},
    {"FILTER ENV", {0.90, 0.55, 0.20}, kFltEnv, COUNT(kFltEnv)},
    {"KEY DEPTH",  RGB_SECTION_CONTROL, kTouch, COUNT(kTouch)},
};

static const tPanelSection kGlobalSections[]     = {
    {"PLAY",   RGB_SECTION_PLAY,   kPlay,   COUNT(kPlay)  },
    {"OUTPUT", RGB_SECTION_OUTPUT, kOutput, COUNT(kOutput)},
};

const tPanelPage           kSubtractivePages[]   = {
    {"OSC",    kOscSections,    COUNT(kOscSections),    NULL},
    {"FILTER", kFilterSections, COUNT(kFilterSections), NULL},
    {"ENV",    kEnvSections,    COUNT(kEnvSections),    NULL},
    {"GLOBAL", kGlobalSections, COUNT(kGlobalSections), NULL},
};

const uint32_t             kSubtractivePageCount = COUNT(kSubtractivePages);

static int32_t step(double normalized, int32_t steps) {
    return (int32_t)lround(normalized * steps);
}

// notes §2
static double cutoff_hz(double normalized) {
    return CUTOFF_MIN_HZ * pow(CUTOFF_MAX_HZ / CUTOFF_MIN_HZ, normalized);
}

// notes §3: resonance 0 is bandwidth 1 (none), resonance 1 is bandwidth 0.01
static double bandwidth(double resonance) {
    return 1.0 - (0.99 * resonance);
}

static int32_t osc_transpose(uint32_t id) {
    if (id == kSubOsc1Octave) {
        return 12 * (step(panel_value(kSubOsc1Octave), OCTAVE_STEPS) - 2);
    }
    return (12 * (step(panel_value(kSubOsc2Octave), OCTAVE_STEPS) - 2)) + (step(panel_value(kSubOsc2Semi), SEMI_STEPS) - 12);
}

// notes §4: X in kHz, tracking the key one to one, its zero point moved to transpose
// notes §4: X in kHz from a zero point below the keyboard (16 x the key's pitch), x 0.25, x the ratio macro
static void pitch_formula(tHakenMessage * m, uint8_t formula, uint32_t ratioMacro) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,          0}, {kIdSgW,              0}, {kIdHeightW,          0}, {kIdScaleW,                      0},
        {kIdTransX,  TRANS_KHZ}, {kIdMultX,  MULT_1     }, {kIdZeroX,   PITCH_ZERO},
        {kIdNegBegX,         0}, {kIdVBegX,            0}, {kIdNegEndX,          0}, {kIdVEndX,   HEIGHT_ONE           },
        {kIdAncOp,   ANC_MUL  }, {kIdAncVal, ANC_QUARTER}, {kIdAncOp2,  ANC_MUL   }, {kIdAncVal2, ANC_MACRO(ratioMacro)},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// the ratio macro: 2^(semitones/12) / 4, so -2..+2 octaves fit a macro's 0..1
static double ratio_macro(int32_t semitones) {
    return pow(2.0, semitones / 12.0) / 4.0;
}

// notes §5: W is a height times a macro; X, Y and Z are left out
static void macro_formula(tHakenMessage * m, uint8_t formula, uint8_t multiplier, uint32_t macro) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,           0}, {kIdSgW,                            0}, {kIdMultW,   multiplier},
        {kIdScaleW, SCALE_MACRO}, {kIdSWMacr, HAKEN_MACRO_SELECT(macro)}, {kIdHeightW, HEIGHT_ONE},
        {kIdVBegX,            0}, {kIdVEndX,                          0},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// notes §2: the cutoff in kHz plus the filter envelope (formula S, already in kHz)
static void cutoff_formula(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,           0}, {kIdSgW,                                   0}, {kIdMultW,   MULT_10   },
        {kIdScaleW, SCALE_MACRO}, {kIdSWMacr, HAKEN_MACRO_SELECT(MACRO_CUTOFF)}, {kIdHeightW, HEIGHT_ONE},
        {kIdVBegX,            0}, {kIdVEndX,                                 0},
        {kIdAncOp,  ANC_ADD    }, {kIdAncVal, ANC_FORMULA(FORM_FLT_ENV)       },
    };

    haken_formula(m, FORM_CUTOFF, pokes, COUNT(pokes));
}

// notes §8: a stage's time, exponential on the dial, and the SG rate that takes that long, as a macro
static double env_time_s(double normalized) {
    return TIME_MIN_S * pow(TIME_MAX_S / TIME_MIN_S, normalized);
}

static double rate_macro(double normalized) {
    return (1.0 / env_time_s(normalized)) / RATE_MAX_HZ;
}

// notes §11: persistence's time constant, measured on the Osmose (findings 2026-11-23), ln tau between the points
static double release_t60_s(int32_t persistence) {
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

// notes §9: a constant W - gate or SG shape - and up to two ancillary operations
typedef struct {
    uint8_t sgW, shapeW, multW;
    uint8_t ancOp, ancVal, ancOp2, ancVal2;
    uint8_t scaleMacro;                 // 0 for none
    uint8_t negW;                       // notes §17: with it, the height is read as height / 100 - 1
    uint8_t height;                     // 0 means 1.00 (HEIGHT_ONE)
    uint8_t persist;                    // persistence: the release, on the attack formulas
} tEnvFormula;

static uint8_t env_height(uint8_t height) {
    if (height == HEIGHT_MINUS_ONE) {
        return 0;
    }
    return (height != 0) ? height : HEIGHT_ONE;
}

static void env_formula(tHakenMessage * m, uint8_t formula, tEnvFormula f) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,                                                 0}, {kIdShapeW,  f.shapeW                                                             }, {kIdSgW,    f.sgW   }, {kIdMultW,   f.multW  },
        {kIdScaleW,  (uint8_t)((f.scaleMacro != 0) ? SCALE_MACRO : 0)}, {kIdSWMacr,  (uint8_t)((f.scaleMacro != 0) ? HAKEN_MACRO_SELECT(f.scaleMacro) : 0)},
        {kIdNegW,    f.negW                                          }, {kIdHeightW, env_height(f.height)                                                 }, {kIdVBegX,         0}, {kIdVEndX,           0},
        {kIdAncOp,   f.ancOp                                         }, {kIdAncVal,  f.ancVal                                                             }, {kIdAncOp2, f.ancOp2}, {kIdAncVal2, f.ancVal2},
        {kIdInterp,                                                 0}, // notes §14: the default 40 lagged a 10 ms attack by about as much again
        {kIdPersist, f.persist                                       },
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

#define ANC_NONE    ANC_MUL, 3                  // multiply by 1.0: the base record's identity

// notes §20: gate x ((1 - t) + t x Z^2), Z the Osmose key's depth (0 at the top, 1 halfway down)
static uint8_t touch_floor(double touch) {
    return (uint8_t)lround((1.0 - touch) * 100.0);
}

static void amp_gate_formula(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,  FORM_W_TIMES_SUM}, {kIdSgW,     SG_GATED  }, {kIdMultW,   MULT_1}, {kIdHeightW, HEIGHT_ONE                              }, {kIdScaleW, 0},
        {kIdVBegX,                  0}, {kIdVEndX,            0},
        {kIdTransZ,  TRANS_SQUARED   }, {kIdMultZ,   MULT_1    }, {kIdNegBegZ,      0}, {kIdVBegZ,   touch_floor(panel_value(kSubTouchLevel))},
        {kIdNegEndZ,                0}, {kIdVEndZ,   HEIGHT_ONE},
        {kIdInterp,                 0}, {kIdPersist,          0},
    };

    haken_formula(m, FORM_AMP_GATE, pokes, COUNT(pokes));
}

static void envelope_formulas(tHakenMessage * m) {
    const uint8_t sg1 = SG_FIRST + SG_AMP_ATTACK - 1, sg2 = SG_FIRST + SG_AMP_DECAY - 1;
    const uint8_t sg3 = SG_FIRST + SG_FLT_ATTACK - 1, sg4 = SG_FIRST + SG_FLT_DECAY - 1;

    // notes §18: release is a gate with persistence; nothing is stopped at key-up
    amp_gate_formula(m);
    env_formula(m, FORM_FLT_GATE, (tEnvFormula){SG_GATED, 0, MULT_1, ANC_NONE, ANC_NONE, 0});
    env_formula(m, FORM_HALF_GATE, (tEnvFormula){SG_GATED, 0, MULT_1, ANC_NONE, ANC_NONE, 0, 0, HEIGHT_HALF});
    // notes §22: the attack SGs are stopped at key-up, so they rest at 0 for the next note
    env_formula(m, FORM_TRIGGER, (tEnvFormula){SG_GATED, 0, MULT_1, ANC_SUB, ANC_HALF, ANC_NONE, 0});

    macro_formula(m, FORM_AMP_ATTACK_RATE, MULT_100, MACRO_AMP_ATTACK);
    macro_formula(m, FORM_AMP_DECAY_RATE, MULT_100, MACRO_AMP_DECAY);
    env_formula(m, FORM_AMP_ENDED, (tEnvFormula){sg1, SHAPE_PULSE_END, MULT_1, ANC_NONE, ANC_NONE, 0});
    env_formula(m, FORM_AMP_DECAY_START, (tEnvFormula){sg1, SHAPE_RAMP_UP, MULT_1, ANC_SUB, ANC_FORMULA(FORM_HALF_GATE), ANC_ADD, ANC_FORMULA(FORM_AMP_ENDED), 0, 0, HEIGHT_HALF});
    env_formula(m, FORM_AMP_ATTACK, (tEnvFormula){sg1, SHAPE_RAMP_UP, MULT_1, ANC_MUL, ANC_FORMULA(FORM_AMP_GATE), ANC_NONE, 0, 0, 0,
                                                  (uint8_t)step(panel_value(kSubAmpRelease), PERSIST_STEPS)});
    // notes §16: the decay is 1 - (ramp up x depth), its SG held stopped until the attack ends
    env_formula(m, FORM_AMP, (tEnvFormula){sg2, SHAPE_RAMP_UP, MULT_1, ANC_ADD, ANC_ONE, ANC_MUL, ANC_FORMULA(FORM_AMP_ATTACK), MACRO_AMP_DECAY_DEPTH, 1, HEIGHT_MINUS_ONE});

    macro_formula(m, FORM_FLT_ATTACK_RATE, MULT_100, MACRO_FLT_ATTACK);
    macro_formula(m, FORM_FLT_DECAY_RATE, MULT_100, MACRO_FLT_DECAY);
    env_formula(m, FORM_FLT_ENDED, (tEnvFormula){sg3, SHAPE_PULSE_END, MULT_1, ANC_NONE, ANC_NONE, 0});
    env_formula(m, FORM_FLT_DECAY_START, (tEnvFormula){sg3, SHAPE_RAMP_UP, MULT_1, ANC_SUB, ANC_FORMULA(FORM_HALF_GATE), ANC_ADD, ANC_FORMULA(FORM_FLT_ENDED), 0, 0, HEIGHT_HALF});
    env_formula(m, FORM_FLT_ATTACK, (tEnvFormula){sg3, SHAPE_RAMP_UP, MULT_10, ANC_MUL, ANC_FORMULA(FORM_FLT_GATE), ANC_NONE, 0, 0, 0,
                                                  (uint8_t)step(panel_value(kSubFltRelease), PERSIST_STEPS)});
    env_formula(m, FORM_FLT_ENV, (tEnvFormula){sg4, SHAPE_RAMP_UP, MULT_1, ANC_ADD, ANC_MACRO(MACRO_FLT_AMOUNT), ANC_MUL, ANC_FORMULA(FORM_FLT_ATTACK),
                                               MACRO_FLT_DECAY_DEPTH, 1, HEIGHT_MINUS_ONE});
}

// notes §12: every cell of the layout, used both to write it and to recognise it
typedef struct {
    uint8_t row, column, formula;
} tCell;

static const tCell kCells[] = {
    {kHakenRowDirect1,                   HAKEN_OSCFIL_F_COLUMN(BANK_OSC1),    FORM_OSC1_PITCH     },
    {kHakenRowDirect1,                   HAKEN_OSCFIL_F_COLUMN(BANK_OSC2),    FORM_OSC2_PITCH     },
    {kHakenRowDirect1,                   HAKEN_OSCFIL_B_COLUMN(BANK_OSC1),    FORM_OSC1_SHAPE     },
    {kHakenRowDirect1,                   HAKEN_OSCFIL_B_COLUMN(BANK_OSC2),    FORM_OSC2_SHAPE     },
    {kHakenRowOscFil1 + BANK_OSC1 - 1,   HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER), FORM_OSC1_LEVEL     },
    {kHakenRowOscFil1 + BANK_OSC2 - 1,   HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER), FORM_OSC2_LEVEL     },
    {kHakenRowDirect1,                   HAKEN_OSCFIL_F_COLUMN(BANK_FILTER),  FORM_CUTOFF         },
    {kHakenRowDirect1,                   HAKEN_OSCFIL_B_COLUMN(BANK_FILTER),  FORM_BANDWIDTH      },
    {kHakenRowOscFil1 + BANK_FILTER - 1, kHakenColSL,                         FORM_AMP            },
    {kHakenRowOscFil1 + BANK_FILTER - 1, kHakenColSR,                         FORM_AMP            },
    {kHakenRowDirect1,                   HAKEN_SG_F_COLUMN(SG_AMP_ATTACK),    FORM_AMP_ATTACK_RATE},
    {kHakenRowDirect1,                   HAKEN_SG_T_COLUMN(SG_AMP_ATTACK),    FORM_TRIGGER        },
    {kHakenRowDirect1,                   HAKEN_SG_F_COLUMN(SG_AMP_DECAY),     FORM_AMP_DECAY_RATE },
    {kHakenRowDirect1,                   HAKEN_SG_T_COLUMN(SG_AMP_DECAY),     FORM_AMP_DECAY_START},
    {kHakenRowDirect1,                   HAKEN_SG_F_COLUMN(SG_FLT_ATTACK),    FORM_FLT_ATTACK_RATE},
    {kHakenRowDirect1,                   HAKEN_SG_T_COLUMN(SG_FLT_ATTACK),    FORM_TRIGGER        },
    {kHakenRowDirect1,                   HAKEN_SG_F_COLUMN(SG_FLT_DECAY),     FORM_FLT_DECAY_RATE },
    {kHakenRowDirect1,                   HAKEN_SG_T_COLUMN(SG_FLT_DECAY),     FORM_FLT_DECAY_START},
};

static void sg_types(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_AMP_ATTACK), HAKEN_SG_SINGLE_CYCLE}, {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_AMP_DECAY), HAKEN_SG_SINGLE_CYCLE},
        {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_FLT_ATTACK), HAKEN_SG_SINGLE_CYCLE}, {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_FLT_DECAY), HAKEN_SG_SINGLE_CYCLE},
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

// notes §10: the filter envelope's two macros both carry the amount
static void filter_env_depths(tHakenMessage * m) {
    double sustain = panel_value(kSubFltSustain);
    double amount  = panel_value(kSubFltAmount);

    haken_macro(m, MACRO_FLT_DECAY_DEPTH, (1.0 - sustain) * amount);
    haken_macro(m, MACRO_FLT_AMOUNT, amount);
}

static void bank_type(tHakenMessage * m, uint8_t bank, uint8_t type) {
    const tHakenPoke poke = {(uint8_t)HAKEN_MAT_POKE_OSCFIL_TYPE(bank), type};

    haken_pokes(m, kHakenStreamMat, &poke, 1);
}

// notes §15: a persistence edit selects its formula, and the instrument answers each selection with the whole
// formula, so a drag sends the latest value at most every PERSIST_GAP_S
typedef struct {
    bool    held;
    uint8_t value;
    double  sentAt;
} tHeldPoke;

enum {
    kHeldPersist = 0,
    kHeldTouch,
    kHeldKinds
};

static const uint8_t kHeldIds[kHeldKinds] = {63, 58};   // idPersist, idVBegZ
static tHeldPoke     gHeld[HAKEN_FORMULAS][kHeldKinds];

static double now_s(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}

static void hold_poke(uint8_t formula, int kind, uint8_t value) {
    gHeld[formula][kind].held  = true;
    gHeld[formula][kind].value = value;
}

static void hold_persistence(uint8_t formula, double v) {
    hold_poke(formula, kHeldPersist, (uint8_t)step(v, PERSIST_STEPS));
}

void subtractive_tick(void) {
    double now = now_s();

    for (uint8_t f = 0; f < HAKEN_FORMULAS; f++) {
        for (int k = 0; k < kHeldKinds; k++) {
            tHeldPoke * h = &gHeld[f][k];

            if (h->held && ((now - h->sentAt) >= PERSIST_GAP_S)) {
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

static uint8_t gPolyphony  = DEFAULT_POLYPHONY;   // what POLY restores: the sound's own, when read back
static uint8_t gExpandable = 1;

static void play_mode(tHakenMessage * m) {
    bool             mono    = step(panel_value(kSubPlayMode), 1) == 1;
    const tHakenPoke pokes[] = {
        {MAT_POKE_POLY,       mono ? (uint8_t)1 : gPolyphony },
        {MAT_POKE_EXPANDABLE, mono ? (uint8_t)0 : gExpandable},   // notes §21: else base polyphony 1 is tripled
        {MAT_POKE_MONO_FUNC,  kMonoFuncIds[step(panel_value(kSubMonoMode), COUNT(kMonoModes) - 1)]},
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

// one control's messages, appended
static void control_messages(tHakenMessage * m, uint32_t id, double v) {
    switch (id) {
        case kSubOsc1Type:
            bank_type(m, BANK_OSC1, kOscTypeIds[step(v, COUNT(kOscTypes) - 1)]);
            break;
        case kSubOsc2Type:
            bank_type(m, BANK_OSC2, kOscTypeIds[step(v, COUNT(kOscTypes) - 1)]);
            break;
        case kSubOsc1Shape:
            haken_macro(m, MACRO_OSC1_SHAPE, v);
            break;
        case kSubOsc2Shape:
            haken_macro(m, MACRO_OSC2_SHAPE, v);
            break;
        case kSubOsc1Octave:
            haken_macro(m, MACRO_OSC1_RATIO, ratio_macro(osc_transpose(kSubOsc1Octave)));
            break;
        case kSubOsc2Octave:
        case kSubOsc2Semi:
            haken_macro(m, MACRO_OSC2_RATIO, ratio_macro(osc_transpose(kSubOsc2Octave)));
            break;
        case kSubMixOsc1:
            haken_macro(m, MACRO_OSC1_LEVEL, v);
            break;
        case kSubMixOsc2:
            haken_macro(m, MACRO_OSC2_LEVEL, v);
            break;
        case kSubFilterType:
            bank_type(m, BANK_FILTER, kFilterIds[step(v, COUNT(kFilterTypes) - 1)]);
            break;
        case kSubFilterCutoff:
            haken_macro(m, MACRO_CUTOFF, cutoff_hz(v) / CUTOFF_MAX_HZ);
            break;
        case kSubFilterResonance:
            haken_macro(m, MACRO_BANDWIDTH, bandwidth(v));
            break;
        case kSubPreGain:
            haken_cc(m, kHakenCh1, CC_PRE, (uint8_t)step(v, 127));
            break;
        case kSubPostGain:
            haken_cc(m, kHakenCh1, CC_POST, (uint8_t)step(v, 127));
            break;
        case kSubReverbMix:
            haken_cc(m, kHakenCh1, CC_RECI_MIX, (uint8_t)step(v, 127));
            break;
        case kSubVolume:
            haken_cc(m, kHakenCh1, CC_VOLUME, (uint8_t)step(v, 127));
            break;
        case kSubTouchLevel:
            hold_poke(FORM_AMP_GATE, kHeldTouch, touch_floor(v));
            break;
        case kSubPlayMode:
        case kSubMonoMode:
            play_mode(m);
            break;
        case kSubAmpAttack:
            haken_macro(m, MACRO_AMP_ATTACK, rate_macro(v));
            break;
        case kSubAmpDecay:
            haken_macro(m, MACRO_AMP_DECAY, rate_macro(v));
            break;
        case kSubAmpSustain:
            haken_macro(m, MACRO_AMP_DECAY_DEPTH, 1.0 - v);
            break;
        case kSubAmpRelease:
            hold_persistence(FORM_AMP_ATTACK, v);
            break;
        case kSubFltAttack:
            haken_macro(m, MACRO_FLT_ATTACK, rate_macro(v));
            break;
        case kSubFltDecay:
            haken_macro(m, MACRO_FLT_DECAY, rate_macro(v));
            break;
        case kSubFltSustain:
        case kSubFltAmount:
            filter_env_depths(m);
            break;
        case kSubFltRelease:
            hold_persistence(FORM_FLT_ATTACK, v);
            break;
        default:
            break;
    }
}

void subtractive_changed(uint32_t id, double normalized) {
    tHakenMessage m;

    haken_message_clear(&m);
    control_messages(&m, id, normalized);
    haken_midi_send(&m);
}

// notes §6
void subtractive_send_template(void) {
    static tHakenMessage m;

    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatClear);

    pitch_formula(&m, FORM_OSC1_PITCH, MACRO_OSC1_RATIO);
    pitch_formula(&m, FORM_OSC2_PITCH, MACRO_OSC2_RATIO);
    macro_formula(&m, FORM_OSC1_SHAPE, MULT_1, MACRO_OSC1_SHAPE);
    macro_formula(&m, FORM_OSC2_SHAPE, MULT_1, MACRO_OSC2_SHAPE);
    macro_formula(&m, FORM_OSC1_LEVEL, MULT_1, MACRO_OSC1_LEVEL);
    macro_formula(&m, FORM_OSC2_LEVEL, MULT_1, MACRO_OSC2_LEVEL);
    cutoff_formula(&m);
    macro_formula(&m, FORM_BANDWIDTH, MULT_1, MACRO_BANDWIDTH);
    haken_midi_send(&m);               // notes §6: in batches, each under HAKEN_MESSAGE_MAX, a pause between
    haken_message_clear(&m);
    envelope_formulas(&m);
    haken_midi_send(&m);
    haken_message_clear(&m);
    sg_types(&m);

    for (uint32_t i = 0; i < COUNT(kCells); i++) {
        haken_matrix_cell(&m, kCells[i].row, kCells[i].column, kCells[i].formula);
    }

    for (uint32_t id = 0; id < kSubControlCount; id++) {
        if ((id == kSubAmpRelease) || (id == kSubFltRelease) || (id == kSubTouchLevel) || (id == kSubMonoMode)) { // in a formula, or sent with another
        } else if (id != kSubOsc2Semi) {                                                                          // Octave 2 sends Semi's ratio too
            control_messages(&m, id, panel_value(id));
        }
    }

    haken_text_stream(&m, kHakenStreamName, SUBTRACTIVE_PRESET_NAME);
    haken_midi_send(&m);
}

bool subtractive_text(uint32_t id, double v, char * out, size_t size) {
    switch (id) {
        case kSubOsc1Shape:
        case kSubOsc2Shape:
            snprintf(out, size, "S %.2f", v);
            return true;

        case kSubOsc2Semi:
            snprintf(out, size, "%+d st", step(v, SEMI_STEPS) - 12);
            return true;

        case kSubMixOsc1:
        case kSubMixOsc2:
            snprintf(out, size, "%d%%", (int)lround(v * 100.0));
            return true;

        case kSubFilterCutoff:
        {
            double hz = cutoff_hz(v);

            if (hz >= 1000.0) {
                snprintf(out, size, "%.2f kHz", hz / 1000.0);
            } else {
                snprintf(out, size, "%d Hz", (int)lround(hz));
            }
            return true;
        }
        case kSubFilterResonance:
        case kSubAmpSustain:
        case kSubFltSustain:
        case kSubFltAmount:
        case kSubTouchLevel:
            snprintf(out, size, "%d%%", (int)lround(v * 100.0));
            return true;

        case kSubAmpAttack:
        case kSubAmpDecay:
        case kSubFltAttack:
        case kSubFltDecay:
        {
            double t = env_time_s(v);

            if (t < 1.0) {
                snprintf(out, size, "%d ms", (int)lround(t * 1000.0));
            } else {
                snprintf(out, size, "%.2f s", t);
            }
            return true;
        }
        case kSubAmpRelease:
        case kSubFltRelease:
        {
            double t = release_t60_s(step(v, PERSIST_STEPS));

            if (t < 1.0) {
                snprintf(out, size, "%d ms", (int)lround(t * 1000.0));
            } else {
                snprintf(out, size, "%.1f s", t);
            }
            return true;
        }

        default:
            return false;
    }
}

// notes §12: our layout, exactly - every cell of it and no other, and banks of the kinds the panel offers
static int index_of(const uint8_t * ids, uint32_t count, uint8_t id) {
    for (uint32_t i = 0; i < count; i++) {
        if (ids[i] == id) {
            return (int)i;
        }
    }

    return -1;
}

bool subtractive_matches(const tHakenPreset * p) {
    uint32_t used = 0;

    for (uint32_t r = 0; r < HAKEN_ROWS; r++) {
        for (uint32_t c = 0; c < HAKEN_COLUMNS; c++) {
            used += (p->matrix[r][c] != 0) ? 1u : 0u;
        }
    }

    if (used != COUNT(kCells)) {
        return false;
    }

    for (uint32_t i = 0; i < COUNT(kCells); i++) {
        if (p->matrix[kCells[i].row][kCells[i].column] != kCells[i].formula) {
            return false;
        }
    }

    return (index_of(kOscTypeIds, COUNT(kOscTypeIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC1)]) >= 0)
           && (index_of(kOscTypeIds, COUNT(kOscTypeIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC2)]) >= 0)
           && (index_of(kFilterIds, COUNT(kFilterIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER)]) >= 0);
}

static double clamp01(double v) {
    return (v < 0.0) ? 0.0 : ((v > 1.0) ? 1.0 : v);
}

// the inverses of the laws above
static double time_from_rate_macro(double macro) {
    double seconds = (macro > 0.0) ? (1.0 / (macro * RATE_MAX_HZ)) : TIME_MAX_S;

    return clamp01(log(seconds / TIME_MIN_S) / log(TIME_MAX_S / TIME_MIN_S));
}

static double cutoff_from_macro(double macro) {
    double hz = macro * CUTOFF_MAX_HZ;

    return (hz <= CUTOFF_MIN_HZ) ? 0.0 : clamp01(log(hz / CUTOFF_MIN_HZ) / log(CUTOFF_MAX_HZ / CUTOFF_MIN_HZ));
}

static void set_choice(uint32_t id, int index, int32_t steps) {
    if (index >= 0) {
        panel_set_value(id, (double)index / steps);
    }
}

static int32_t transpose_from_ratio(double macro) {
    return (macro > 0.0) ? (int32_t)lround(12.0 * log2(macro * 4.0)) : 0;
}

static void read_back_transpose(const tHakenPreset * p) {
    int32_t t1     = transpose_from_ratio(p->macro[MACRO_OSC1_RATIO]);
    int32_t t2     = transpose_from_ratio(p->macro[MACRO_OSC2_RATIO]);
    int32_t octave = (int32_t)lround(t2 / 12.0);

    t1     = (t1 < -24) ? -24 : ((t1 > 24) ? 24 : t1);
    octave = (octave < -2) ? -2 : ((octave > 2) ? 2 : octave);
    panel_set_value(kSubOsc1Octave, clamp01(((t1 / 12.0) + 2.0) / OCTAVE_STEPS));
    panel_set_value(kSubOsc2Octave, (double)(octave + 2) / OCTAVE_STEPS);
    panel_set_value(kSubOsc2Semi, clamp01((double)((t2 - (12 * octave)) + 12) / SEMI_STEPS));
}

// notes §13
void subtractive_read_back(const tHakenPreset * p) {
    set_choice(kSubOsc1Type, index_of(kOscTypeIds, COUNT(kOscTypeIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC1)]), COUNT(kOscTypes) - 1);
    set_choice(kSubOsc2Type, index_of(kOscTypeIds, COUNT(kOscTypeIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC2)]), COUNT(kOscTypes) - 1);
    set_choice(kSubFilterType, index_of(kFilterIds, COUNT(kFilterIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER)]), COUNT(kFilterTypes) - 1);

    panel_set_value(kSubOsc1Shape, clamp01(p->macro[MACRO_OSC1_SHAPE]));
    panel_set_value(kSubOsc2Shape, clamp01(p->macro[MACRO_OSC2_SHAPE]));
    panel_set_value(kSubMixOsc1, clamp01(p->macro[MACRO_OSC1_LEVEL]));
    panel_set_value(kSubMixOsc2, clamp01(p->macro[MACRO_OSC2_LEVEL]));
    panel_set_value(kSubFilterCutoff, cutoff_from_macro(p->macro[MACRO_CUTOFF]));
    panel_set_value(kSubFilterResonance, clamp01((1.0 - p->macro[MACRO_BANDWIDTH]) / 0.99));

    panel_set_value(kSubAmpAttack, time_from_rate_macro(p->macro[MACRO_AMP_ATTACK]));
    panel_set_value(kSubAmpDecay, time_from_rate_macro(p->macro[MACRO_AMP_DECAY]));
    panel_set_value(kSubAmpSustain, clamp01(1.0 - p->macro[MACRO_AMP_DECAY_DEPTH]));
    panel_set_value(kSubFltAttack, time_from_rate_macro(p->macro[MACRO_FLT_ATTACK]));
    panel_set_value(kSubFltDecay, time_from_rate_macro(p->macro[MACRO_FLT_DECAY]));

    double amount = p->macro[MACRO_FLT_AMOUNT];

    panel_set_value(kSubFltAmount, clamp01(amount));

    if (amount > 0.0) {
        panel_set_value(kSubFltSustain, clamp01(1.0 - (p->macro[MACRO_FLT_DECAY_DEPTH] / amount)));
    }
    read_back_transpose(p);

    if (p->matPoke[MAT_POKE_POLY] > 1) {
        gPolyphony  = p->matPoke[MAT_POKE_POLY];
        gExpandable = p->matPoke[MAT_POKE_EXPANDABLE];
    }
    panel_set_value(kSubPlayMode, (p->matPoke[MAT_POKE_POLY] == 1) ? 1.0 : 0.0);
    set_choice(kSubMonoMode, index_of(kMonoFuncIds, COUNT(kMonoFuncIds), p->matPoke[MAT_POKE_MONO_FUNC]), COUNT(kMonoModes) - 1);
    panel_set_value(kSubPreGain, p->ch1[CC_PRE] / 127.0);
    panel_set_value(kSubPostGain, p->ch1[CC_POST] / 127.0);
    panel_set_value(kSubReverbMix, p->ch1[CC_RECI_MIX] / 127.0);
}

// The formulas a read-back needs that the configuration reply does not carry
const uint8_t  kSubtractiveFormulas[]   = {FORM_AMP_GATE, FORM_AMP_ATTACK, FORM_FLT_ATTACK};
const uint32_t kSubtractiveFormulaCount = COUNT(kSubtractiveFormulas);

bool subtractive_formulas_complete(const tHakenPreset * p) {
    for (uint32_t i = 0; i < kSubtractiveFormulaCount; i++) {
        if (!p->formulaRead[kSubtractiveFormulas[i]]) {
            return false;
        }
    }

    return true;
}

void subtractive_read_back_formulas(const tHakenPreset * p) {
    if (p->formulaRead[FORM_AMP_GATE]) {
        panel_set_value(kSubTouchLevel, clamp01(1.0 - (p->formula[FORM_AMP_GATE][kIdVBegZ] / 100.0)));
    }

    if (p->formulaRead[FORM_AMP_ATTACK]) {
        panel_set_value(kSubAmpRelease, p->formula[FORM_AMP_ATTACK][kIdPersist] / (double)PERSIST_STEPS);
    }

    if (p->formulaRead[FORM_FLT_ATTACK]) {
        panel_set_value(kSubFltRelease, p->formula[FORM_FLT_ATTACK][kIdPersist] / (double)PERSIST_STEPS);
    }
}
