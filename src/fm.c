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
// Notes: Docs/code-notes/fm.c.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fm.h"
#include "hakenProtocol.h"
#include "hakenMidi.h"
#include "templateParts.h"
#include "synthlibDefs.h"

#define COUNT(a)    (sizeof(a) / sizeof((a)[0]))

// notes §1: four DSF oscillators, Osc/Filter banks 1-4; formulas are fixed roles
enum {
    R_PITCH1 = 0,
    R_PITCH2,
    R_PITCH3,
    R_PITCH4,
    R_LEVEL1,
    R_LEVEL2,
    R_LEVEL3,
    R_LEVEL4,
    R_BRIGHT1,
    R_BRIGHT2,
    R_BRIGHT3,
    R_BRIGHT4,
    R_FEEDBACK,
    R_INDEX,
    R_ENV_PART,
    R_MOD_SCALE,
    R_AMP_GATE,
    R_AMP_ATTACK_RATE,
    R_AMP_DECAY_RATE,
    R_AMP_ENDED,
    R_AMP_DECAY_START,
    R_AMP_ATTACK,
    R_AMP,
    R_MOD_GATE,
    R_MOD_ATTACK_RATE,
    R_MOD_DECAY_RATE,
    R_MOD_ENDED,
    R_MOD_DECAY_START,
    R_MOD_ATTACK,
    R_MOD_ENV,
    kRoleCount
};

_Static_assert(kRoleCount <= 43, "every role needs a formula of its own");

#define FORM(role)    ((uint8_t)((role) + 1))   // A is role 0

// notes §3: i..vi are the Osmose's own knobs
#define MACRO_INDEX               (1) // i
#define MACRO_FEEDBACK            (2) // ii
#define MACRO_ENV_AMOUNT          (3) // iii
#define MACRO_AMP_RELEASE         (4) // iv: blends the amp release's persistence
#define MACRO_OP2_LEVEL           (5) // v
#define MACRO_MOD                 (6) // vi: the mod slider's
#define MACRO_OP1_LEVEL           (7)
#define MACRO_OP3_LEVEL           (8)
#define MACRO_OP4_LEVEL           (9)
#define MACRO_RATIO(op)     (9 + (op))       // m10..m13: ratio / RATIO_SPAN
#define MACRO_BRIGHT(op)    (13 + (op))      // m14..m17
#define MACRO_AMP_ATTACK          (18)       // a rate over RATE_MAX_HZ
#define MACRO_AMP_DECAY           (19)
#define MACRO_AMP_DECAY_DEPTH     (20)       // 1 - sustain
#define MACRO_MOD_ATTACK          (21)
#define MACRO_MOD_DECAY           (22)
#define MACRO_MOD_DECAY_DEPTH     (23)
#define MACRO_MOD_RELEASE         (24)
#define MACRO_LAYOUT              (48)       // notes §2: FM_LAYOUT_BASE + the algorithm + 8 x the Bright mask, over 0x2000
#define FM_LAYOUT_BASE            (0x1000)   // the subtractive layout's words are 1..256
#define FM_LAYOUT_WORDS           (8 * 16)   // 8 algorithms x 16 Bright masks

#define SG_AMP_ATTACK             (1)
#define SG_AMP_DECAY              (2)
#define SG_MOD_ATTACK             (3)
#define SG_MOD_DECAY              (4)

#define RATIO_SPAN                (16.0)     // notes §4: the pitch formula is 16 x the key x the ratio macro
#define FINE_CENTS                (50.0)
#define FEEDBACK_HEIGHT           (20)       // notes §5: a fifth of a cycle at full, the edge of noise
#define SILENT_S                  (1.0)      // notes §9: after the release
#define BRIGHT_HEIGHT             (90)       // DSF S at most 0.9
#define AMP_INTERP                (4)        // subtractive.c notes §61
#define GATE_INTERP               (4)

#define MAT_POKE_POLY             (39)
#define MAT_POKE_MONO_FUNC        (46)
#define MAT_POKE_EXPANDABLE       (11)       // idOkExpPoly
#define MAT_POKE_NO_RECIRC        (15)       // idNoRecirc
#define MAT_POKE_PEDAL2           (53)       // idPedal2: what the mod slider drives
#define CC_MACRO_VI               (17)
#define CC_POST                   (18)
#define CC_PRE                    (26)
#define CC_VOLUME                 (7)
#define MONO_LOUDEST              (3)

#define BANK_PAUSE_MS             (500.0)    // subtractive.c notes §27
#define TYPES_PAUSE_MS            (100.0)    // notes §7: the oscillator and SG types; no delay memory moves
#define TEMPLATE_CELL_PAUSE_MS    (30.0)
#define MEND_CELL_PAUSE_MS        (300.0)
#define REWIRE_PAUSE_MS           (800.0)

// notes §2: which operators are carriers, and which each modulates
typedef struct {
    const char * name;
    uint8_t      carriers;                  // bit k - 1 for operator k
    uint8_t      targets[FM_OPERATORS];     // operator k's targets, as bits
} tAlgorithm;

static const tAlgorithm    kAlgorithms[]        = {
    {"4>3>2>1",   0x1, {0, 0x1, 0x2, 0x4}},
    {"3+4>2>1",   0x1, {0, 0x1, 0x2, 0x2}},
    {"4>3, 2 >1", 0x1, {0, 0x1, 0x1, 0x4}},
    {"2+3+4>1",   0x1, {0, 0x1, 0x1, 0x1}},
    {"2>1, 4>3",  0x5, {0, 0x1,   0, 0x4}},
    {"4>1+2+3",   0x7, {0,   0,   0, 0x7}},
    {"4>3, 1, 2", 0x7, {0,   0,   0, 0x4}},
    {"1+2+3+4",   0xF, {0,   0,   0,   0}},
};

static const char *        kAlgorithmNames[COUNT(kAlgorithms)];

static const char *const   kRatios[]            = {"0.5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14"};
static const double        kRatioValues[]       = {0.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
static const char *const   kCurves[]            = {"LINEAR", "GENTLE", "STEEP"};
static const uint8_t       kCurveIds[]          = {0, 6, 7}; // wRampUp, wGentleUp, wSteepUp
static const char *const   kTouchCurves[]       = {"SOFT", "LINEAR", "HARD"};
static const char *const   kPlayModes[]         = {"POLY", "MONO"};
static const char *const   kMonoModes[]         = {"LEGATO", "RETRIG", "RETRIG LIFT"};
static const uint8_t       kMonoFuncIds[]       = {3, 4, 5};
static const char *const   kMonoPriorities[]    = {"LAST", "LOUDEST"};
static const char *const   kPolyphonies[]       = {"2", "3", "4", "6", "8"};
static const uint8_t       kPolyphonyIds[]      = {2, 3, 4, 6, 8};

static uint32_t            gAlgorithm;     // the layout the cells below describe
static uint32_t            gBrightMask;    // notes §9: the operators with a B cell
static uint32_t            gBrightLeaving; // notes §9: of those, the ones to go when nothing sounds
static bool                gLaidOut;
static bool                gLayoutChanged;

#define OP_CONTROLS(op, level)                                                                                    \
   {FM_OP_CONTROL(op, kFmRatio), "Ratio", ePanelChoice, COUNT(kRatios) - 1, kRatios, 1.0 / (COUNT(kRatios) - 1)}, \
   {FM_OP_CONTROL(op, kFmFine), "Fine", ePanelDial, 100, NULL, 0.5},                                              \
   {FM_OP_CONTROL(op, kFmLevel), "Level", ePanelDial, 100, NULL, level},                                          \
   {FM_OP_CONTROL(op, kFmBright), "Bright", ePanelDial, 100, NULL, 0.0}

static const tPanelControl kOp1[]               = {OP_CONTROLS(1, 0.8)};
static const tPanelControl kOp2[]               = {OP_CONTROLS(2, 0.5)};
static const tPanelControl kOp3[]               = {OP_CONTROLS(3, 0.0)};
static const tPanelControl kOp4[]               = {OP_CONTROLS(4, 0.0)};

static const tPanelControl kAlgorithmControls[] = {
    {kFmAlgorithm, "Algorithm", ePanelChoice, COUNT(kAlgorithms) - 1, kAlgorithmNames, 0.0},
    {kFmIndex,     "Index (i)", ePanelDial,                      100, NULL,            0.5},
    {kFmFeedback,  "Feedback",  ePanelDial,                      100, NULL,            0.0},
    {kFmMod,       "Mod (vi)",  ePanelDial,                      100, NULL,            0.0},
};

static const tPanelControl kAmpEnv[]            = {
    {kFmAmpAttack,  "Attack",  ePanelDial,                 1000, NULL,    0.05},
    {kFmAmpDecay,   "Decay",   ePanelDial,                 1000, NULL,     0.5},
    {kFmAmpSustain, "Sustain", ePanelDial,                  100, NULL,     0.7},
    {kFmAmpRelease, "Release", ePanelDial,   PERSIST_STEPS,      NULL,     0.3},
    {kFmAmpCurve,   "Curve",   ePanelChoice, COUNT(kCurves) - 1, kCurves,  0.0},
};

static const tPanelControl kModEnv[]            = {
    {kFmModAttack,  "Attack",  ePanelDial,                 1000, NULL,     0.0},
    {kFmModDecay,   "Decay",   ePanelDial,                 1000, NULL,    0.45},
    {kFmModSustain, "Sustain", ePanelDial,                  100, NULL,     0.3},
    {kFmModRelease, "Release", ePanelDial,   PERSIST_STEPS,      NULL,     0.3},
    {kFmEnvAmount,  "Amount",  ePanelDial,                  100, NULL,     0.7},
    {kFmModCurve,   "Curve",   ePanelChoice, COUNT(kCurves) - 1, kCurves,  0.0},
};

static const tEnvStage     kAmpEnvStages[]      = {
    {kFmAmpAttack,      SYNTHLIB_ENV_NONE, 1.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kFmAmpDecay,       kFmAmpSustain,     0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {SYNTHLIB_ENV_NONE, kFmAmpSustain,     0.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kFmAmpRelease,     SYNTHLIB_ENV_NONE, 0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
};
static const tEnvelope     kAmpEnvelope         = {kAmpEnvStages, COUNT(kAmpEnvStages), 0.0, TIME_MAX_S, SYNTHLIB_ENV_NONE};

static const tEnvStage     kModEnvStages[]      = {
    {kFmModAttack,      SYNTHLIB_ENV_NONE, 1.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kFmModDecay,       kFmModSustain,     0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {SYNTHLIB_ENV_NONE, kFmModSustain,     0.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kFmModRelease,     SYNTHLIB_ENV_NONE, 0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
};
static const tEnvelope     kModEnvelope         = {kModEnvStages, COUNT(kModEnvStages), 0.0, TIME_MAX_S, SYNTHLIB_ENV_NONE};

static const tPanelControl kTouch[]             = {
    {kFmTouchLevel,       "Level",       ePanelDial,   100, NULL,         1.0},
    {kFmTouchSensitivity, "Sensitivity", ePanelDial,     9, NULL,         0.0},
    {kFmTouchCurve,       "Curve",       ePanelChoice,   2, kTouchCurves, 0.0},
};

static const tPanelControl kPlay[]              = {
    {kFmPlayMode,     "Mode",     ePanelChoice, COUNT(kPlayModes) - 1,   kPlayModes,                                  0.0},
    {kFmMonoMode,     "Mono",     ePanelChoice, COUNT(kMonoModes) - 1,   kMonoModes,                                  0.0},
    {kFmMonoPriority, "Priority", ePanelChoice,                       1, kMonoPriorities,                             0.0},
    {kFmPolyphony,    "Voices",   ePanelChoice, COUNT(kPolyphonies) - 1, kPolyphonies,    2.0 / (COUNT(kPolyphonies) - 1)},
    {kFmGlide,        "Glide",    ePanelDial,                       100, NULL,                                        0.0},
};

static const tPanelControl kOutput[]            = {
    {kFmPreGain,  "Pre",    ePanelDial, 127, NULL,  52.0 / 127.0},  // subtractive.c notes §7
    {kFmPostGain, "Post",   ePanelDial, 127, NULL, 100.0 / 127.0},
    {kFmVolume,   "Volume", ePanelDial, 127, NULL,           1.0},
};

static const tPanelSection kOperatorSections[]  = {
    {"OP 1",      {0.95, 0.55, 0.25}, kOp1,               COUNT(kOp1)              },
    {"OP 2",      {0.95, 0.75, 0.30}, kOp2,               COUNT(kOp2)              },
    {"OP 3",      {0.95, 0.75, 0.30}, kOp3,               COUNT(kOp3)              },
    {"OP 4",      {0.95, 0.75, 0.30}, kOp4,               COUNT(kOp4)              },
    {"ALGORITHM", {0.55, 0.80, 0.85}, kAlgorithmControls, COUNT(kAlgorithmControls)},
};

static const tPanelSection kEnvSections[]       = {
    {"AMP ENV",   {0.85, 0.75, 0.25}, kAmpEnv, COUNT(kAmpEnv), &kAmpEnvelope},
    {"MOD ENV",   {0.90, 0.55, 0.20}, kModEnv, COUNT(kModEnv), &kModEnvelope},
    {"KEY DEPTH", RGB_SECTION_CONTROL, kTouch, COUNT(kTouch)},
};

static const tPanelSection kGlobalSections[]    = {
    {"PLAY",   RGB_SECTION_PLAY,   kPlay,   COUNT(kPlay)  },
    {"OUTPUT", RGB_SECTION_OUTPUT, kOutput, COUNT(kOutput)},
};

const tPanelPage           kFmPages[]           = {
    {"OPERATORS", kOperatorSections, COUNT(kOperatorSections), NULL},
    {"ENV",       kEnvSections,      COUNT(kEnvSections),      NULL},
    {"GLOBAL",    kGlobalSections,   COUNT(kGlobalSections),   NULL},
};

const uint32_t             kFmPageCount         = COUNT(kFmPages);

// ---------------------------------------------------------------- what the controls mean

static uint32_t algorithm_of_panel(void) {
    return (uint32_t)tp_step(panel_value(kFmAlgorithm), COUNT(kAlgorithms) - 1);
}

static bool is_carrier(uint32_t algorithm, uint32_t op) {
    return (kAlgorithms[algorithm].carriers & (1u << (op - 1))) != 0;
}

static uint32_t carrier_count(uint32_t algorithm) {
    uint32_t n = 0;

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        n += is_carrier(algorithm, op) ? 1u : 0u;
    }

    return n;
}

static uint32_t level_macro(uint32_t op) {
    static const uint32_t kMacros[FM_OPERATORS] = {MACRO_OP1_LEVEL, MACRO_OP2_LEVEL, MACRO_OP3_LEVEL, MACRO_OP4_LEVEL};

    return kMacros[op - 1];
}

// notes §4: the ratio x 2^(fine / 1200), over the pitch formula's span
static double ratio_of(uint32_t op) {
    double ratio = kRatioValues[tp_step(panel_value(FM_OP_CONTROL(op, kFmRatio)), COUNT(kRatios) - 1)];
    double cents = (panel_value(FM_OP_CONTROL(op, kFmFine)) - 0.5) * 2.0 * FINE_CENTS;

    return ratio * pow(2.0, cents / 1200.0);
}

static uint8_t curve_shape(uint32_t id) {
    return kCurveIds[tp_step(panel_value(id), COUNT(kCurveIds) - 1)];
}

// ---------------------------------------------------------------- formulas

static void pitch_formulas(tHakenMessage * m) {
    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        tp_pitch_formula(m, FORM(R_PITCH1 + op - 1), ANC_ONE, MACRO_RATIO(op), tp_glide_interp(panel_value(kFmGlide)));
    }
}

// notes §5: a carrier is its level x the amplifier; a modulator its level x the mod envelope x the index, in cycles of phase
static void level_formulas(tHakenMessage * m) {
    uint32_t carriers = carrier_count(gAlgorithm);

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        uint8_t formula = FORM(R_LEVEL1 + op - 1);

        if (is_carrier(gAlgorithm, op)) {
            tp_scaled_formula(m, formula, (tScaledFormula){MULT_1, 0, (uint8_t)(HEIGHT_ONE / carriers), (uint8_t)level_macro(op),
                                                           ANC_MUL, ANC_FORMULA(FORM(R_AMP)), ANC_MUL, ANC_ONE});
        } else {
            tp_scaled_formula(m, formula, (tScaledFormula){MULT_1, 0, HEIGHT_ONE, (uint8_t)level_macro(op),
                                                           ANC_MUL, ANC_FORMULA(FORM(R_MOD_SCALE)), ANC_MUL, ANC_FORMULA(FORM(R_INDEX))});
        }
    }
}

static void bright_formulas(tHakenMessage * m) {
    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        tp_scaled_formula(m, FORM(R_BRIGHT1 + op - 1), (tScaledFormula){MULT_1, 0, BRIGHT_HEIGHT, (uint8_t)MACRO_BRIGHT(op), ANC_NONE, ANC_NONE});
    }
}

// notes §5: the index is macro i plus macro vi (Z replaced by the macro, as the subtractive cutoff's Mod)
static void index_formula(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,                               0}, {kIdSgW,               0}, {kIdMultW,   MULT_1    }, {kIdScaleW,  SCALE_MACRO},
        {kIdSWMacr, HAKEN_MACRO_SELECT(MACRO_INDEX)}, {kIdNegW,              0}, {kIdHeightW, HEIGHT_ONE},
        {kIdVBegX,                                0}, {kIdVEndX,             0},
        {kIdZMacr,  MACRO_MOD                      }, {kIdTransZ, TRANS_LINEAR}, {kIdMultZ,   MULT_1    }, {kIdNegBegZ,           0},{kIdVBegZ, 0}, {kIdNegEndZ, 0}, {kIdVEndZ, HEIGHT_ONE},
        {kIdHBegZ,                                0}, {kIdHEndZ,            12},
    };

    haken_formula(m, FORM(R_INDEX), pokes, COUNT(pokes));
}

// notes §6: the mod envelope's share, 1 - a + a x E: the part a x E, then -a + 1 + that part
static void mod_scale_formulas(tHakenMessage * m) {
    tp_scaled_formula(m, FORM(R_ENV_PART), (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_ENV_AMOUNT, ANC_MUL, ANC_FORMULA(FORM(R_MOD_ENV)), ANC_MUL, ANC_ONE});
    tp_scaled_formula(m, FORM(R_MOD_SCALE), (tScaledFormula){MULT_1, 1, 0, MACRO_ENV_AMOUNT, ANC_ADD, ANC_ONE, ANC_ADD, ANC_FORMULA(FORM(R_ENV_PART))});
}

// subtractive.c notes §9, §16, §18: attack and decay SGs, the release a gate's persistence
static void envelope(tHakenMessage * m, uint32_t role0, uint8_t sgAttack, uint8_t sgDecay, uint32_t attackMacro, uint32_t decayMacro,
                     uint32_t depthMacro, uint32_t releaseMacro, uint32_t curveId, bool amplifier) {
    const uint8_t sg1 = (uint8_t)(SG_FIRST + sgAttack - 1), sg2 = (uint8_t)(SG_FIRST + sgDecay - 1);
    const uint8_t gate = FORM(role0), attackRate = FORM(role0 + 1), decayRate = FORM(role0 + 2), ended = FORM(role0 + 3);
    const uint8_t start = FORM(role0 + 4), attack = FORM(role0 + 5), out = FORM(role0 + 6);

    if (amplifier) {
        tp_amp_gate_formula(m, gate, panel_value(kFmTouchLevel), panel_value(kFmTouchSensitivity), panel_value(kFmTouchCurve), GATE_INTERP);
    } else {
        tp_env_formula(m, gate, (tEnvFormula){SG_GATED, 0, MULT_1, ANC_NONE, ANC_NONE, 0});
    }
    tp_macro_formula(m, attackRate, MULT_100, attackMacro);
    tp_macro_formula(m, decayRate, MULT_100, decayMacro);
    tp_env_formula(m, ended, (tEnvFormula){sg1, SHAPE_PULSE_END, MULT_1, ANC_NONE, ANC_NONE, 0});
    tp_env_formula(m, start, (tEnvFormula){sg1, SHAPE_RAMP_UP, MULT_1, ANC_SUB, ANC_HALF, ANC_ADD, ANC_FORMULA(ended), 0, 0, HEIGHT_HALF});
    tp_env_formula(m, attack, (tEnvFormula){sg1, curve_shape(curveId), MULT_1, ANC_MUL, ANC_FORMULA(gate), ANC_NONE, 0, 0, 0, 0, (uint8_t)releaseMacro});
    tp_env_formula(m, out, (tEnvFormula){sg2, curve_shape(curveId), MULT_1, ANC_ADD, ANC_ONE, ANC_MUL, ANC_FORMULA(attack), (uint8_t)depthMacro, 1, HEIGHT_MINUS_ONE,
                                         .interp = (uint8_t)(amplifier ? AMP_INTERP : 0)});
}

static void send_formulas(void) {
    static tHakenMessage m;

    haken_message_clear(&m);
    pitch_formulas(&m);
    level_formulas(&m);
    bright_formulas(&m);
    tp_scaled_formula(&m, FORM(R_FEEDBACK), (tScaledFormula){MULT_1, 0, FEEDBACK_HEIGHT, MACRO_FEEDBACK, ANC_NONE, ANC_NONE});
    index_formula(&m);
    haken_midi_send(&m);   // in batches under HAKEN_MESSAGE_MAX
    haken_message_clear(&m);
    mod_scale_formulas(&m);
    envelope(&m, R_AMP_GATE, SG_AMP_ATTACK, SG_AMP_DECAY, MACRO_AMP_ATTACK, MACRO_AMP_DECAY, MACRO_AMP_DECAY_DEPTH, MACRO_AMP_RELEASE, kFmAmpCurve, true);
    haken_midi_send(&m);
    haken_message_clear(&m);
    envelope(&m, R_MOD_GATE, SG_MOD_ATTACK, SG_MOD_DECAY, MACRO_MOD_ATTACK, MACRO_MOD_DECAY, MACRO_MOD_DECAY_DEPTH, MACRO_MOD_RELEASE, kFmModCurve, false);
    haken_midi_send(&m);
    haken_message_clear(&m);
}

// ---------------------------------------------------------------- the matrix

typedef struct {
    uint8_t row, column, formula;
    bool    routing;              // notes §7: into an oscillator's phase input - last, paced
} tCell;

#define MAX_CELLS    (48)

static tCell    gCells[MAX_CELLS];
static uint32_t gCellCount;

static void add_cell(uint8_t row, uint8_t column, uint8_t formula, bool routing) {
    if (gCellCount < MAX_CELLS) {
        gCells[gCellCount++] = (tCell){
            row, column, formula, routing
        };
    }
}

// notes §9: an operator's B cell only while its Bright is above 0 - a DSF with one is never a pure sine
static uint32_t bright_mask_of_panel(void) {
    uint32_t mask = 0;

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        mask |= (panel_value(FM_OP_CONTROL(op, kFmBright)) > 0.0) ? (1u << (op - 1)) : 0u;
    }

    return mask;
}

static double layout_word(void) {
    return (double)(FM_LAYOUT_BASE + gAlgorithm + (8 * gBrightMask)) / 0x2000;
}

// notes §2, §9: the cells of an algorithm and the operators that have a Bright
static void lay_out(uint32_t algorithm, uint32_t brightMask) {
    gAlgorithm  = (algorithm < COUNT(kAlgorithms)) ? algorithm : 0;
    gBrightMask = brightMask & 0xF;
    gLaidOut    = true;
    gCellCount  = 0;

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        add_cell(kHakenRowDirect1, (uint8_t)HAKEN_OSCFIL_F_COLUMN(op), FORM(R_PITCH1 + op - 1), false);

        if (gBrightMask & (1u << (op - 1))) {
            add_cell(kHakenRowDirect1, (uint8_t)HAKEN_OSCFIL_B_COLUMN(op), FORM(R_BRIGHT1 + op - 1), false);
        }
    }

    add_cell(kHakenRowDirect1, HAKEN_SG_F_COLUMN(SG_AMP_ATTACK), FORM(R_AMP_ATTACK_RATE), false);
    add_cell(kHakenRowDirect1, HAKEN_SG_T_COLUMN(SG_AMP_ATTACK), kHakenMatW, false);
    add_cell(kHakenRowDirect1, HAKEN_SG_F_COLUMN(SG_AMP_DECAY), FORM(R_AMP_DECAY_RATE), false);
    add_cell(kHakenRowDirect1, HAKEN_SG_T_COLUMN(SG_AMP_DECAY), FORM(R_AMP_DECAY_START), false);
    add_cell(kHakenRowDirect1, HAKEN_SG_F_COLUMN(SG_MOD_ATTACK), FORM(R_MOD_ATTACK_RATE), false);
    add_cell(kHakenRowDirect1, HAKEN_SG_T_COLUMN(SG_MOD_ATTACK), kHakenMatW, false);
    add_cell(kHakenRowDirect1, HAKEN_SG_F_COLUMN(SG_MOD_DECAY), FORM(R_MOD_DECAY_RATE), false);
    add_cell(kHakenRowDirect1, HAKEN_SG_T_COLUMN(SG_MOD_DECAY), FORM(R_MOD_DECAY_START), false);

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        uint8_t row = (uint8_t)(kHakenRowOscFil1 + op - 1);

        if (is_carrier(gAlgorithm, op)) {
            add_cell(row, kHakenColSL, FORM(R_LEVEL1 + op - 1), false);
            add_cell(row, kHakenColSR, FORM(R_LEVEL1 + op - 1), false);
        }
    }

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        for (uint32_t target = 1; target <= FM_OPERATORS; target++) {
            if (kAlgorithms[gAlgorithm].targets[op - 1] & (1u << (target - 1))) {
                add_cell((uint8_t)(kHakenRowOscFil1 + op - 1), (uint8_t)HAKEN_OSCFIL_IN_COLUMN(target), FORM(R_LEVEL1 + op - 1), true);
            }
        }
    }

    add_cell((uint8_t)(kHakenRowOscFil1 + FM_OPERATORS - 1), (uint8_t)HAKEN_OSCFIL_IN_COLUMN(FM_OPERATORS), FORM(R_FEEDBACK), true);   // notes §5
}

static void ensure_laid_out(void) {
    if (!gLaidOut) {
        lay_out(algorithm_of_panel(), bright_mask_of_panel());
    }
}

static void paced_cell(tHakenMessage * m, uint8_t row, uint8_t column, uint8_t value, double pauseMs) {
    haken_matrix_cell(m, row, column, value);
    haken_midi_send(m);
    haken_message_clear(m);
    haken_midi_pause(pauseMs);
}

static void play_mode(tHakenMessage * m) {
    bool             mono    = tp_step(panel_value(kFmPlayMode), 1) == 1;
    const tHakenPoke pokes[] = {
        {MAT_POKE_POLY,       mono ? (uint8_t)1 : kPolyphonyIds[tp_step(panel_value(kFmPolyphony), COUNT(kPolyphonyIds) - 1)]},
        {MAT_POKE_EXPANDABLE,                                                                  0}, // subtractive.c notes §51
        {MAT_POKE_MONO_FUNC,  (uint8_t)(kMonoFuncIds[tp_step(panel_value(kFmMonoMode),             COUNT(kMonoModes) - 1)] + (MONO_LOUDEST * tp_step(panel_value(kFmMonoPriority), 1)))},
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

// notes §1: banks 1-4 DSF oscillators, SGs 1-4 single cycle, the reverb off, the mod slider on vi
static void structural_pokes(tHakenMessage * m) {
    tHakenPoke pokes[2 * FM_OPERATORS + 8];
    uint32_t   n = 0;

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        pokes[n++] = (tHakenPoke){
            (uint8_t)HAKEN_MAT_POKE_OSCFIL_TYPE(op), kHakenOscDsf
        };
        pokes[n++] = (tHakenPoke){
            (uint8_t)HAKEN_MAT_POKE_OSCFIL_OPT(op), 0
        };
    }

    for (uint8_t sg = 1; sg <= 4; sg++) {
        pokes[n++] = (tHakenPoke){
            (uint8_t)HAKEN_MAT_POKE_SG_TYPE(sg), HAKEN_SG_SINGLE_CYCLE
        };
    }

    pokes[n++] = (tHakenPoke){
        MAT_POKE_NO_RECIRC, 1
    };
    pokes[n++] = (tHakenPoke){
        MAT_POKE_PEDAL2, CC_MACRO_VI
    };
    haken_pokes(m, kHakenStreamMat, pokes, n);
    play_mode(m);
}

static bool structural_ok(const tHakenPreset * p) {
    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        if (p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(op)] != kHakenOscDsf) {
            return false;
        }
    }

    for (uint8_t sg = 1; sg <= 4; sg++) {
        if (p->matPoke[HAKEN_MAT_POKE_SG_TYPE(sg)] != HAKEN_SG_SINGLE_CYCLE) {
            return false;
        }
    }

    return true;
}

// ---------------------------------------------------------------- values

static void bright_cell_write(tHakenMessage * m, uint32_t op, bool in) {
    uint32_t bit = 1u << (op - 1);

    lay_out(gAlgorithm, in ? (gBrightMask | bit) : (gBrightMask & ~bit));
    haken_matrix_cell(m, kHakenRowDirect1, (uint8_t)HAKEN_OSCFIL_B_COLUMN(op), in ? FORM(R_BRIGHT1 + op - 1) : 0);
}

// notes §9: Bright leaving 0 adds its cell; returning to 0 leaves it there until nothing sounds. m48 says which are in
static void bright_cell(tHakenMessage * m, uint32_t op) {
    uint32_t bit = 1u << (op - 1);

    if (!gLaidOut) {
        return;
    }

    if ((bright_mask_of_panel() & bit) == 0) {
        gBrightLeaving |= gBrightMask & bit;
        return;
    }
    gBrightLeaving &= ~bit;

    if ((gBrightMask & bit) == 0) {
        bright_cell_write(m, op, true);
        haken_macro(m, MACRO_LAYOUT, layout_word());
    }
}

// notes §9: any matrix cell written cuts the sound for 0.2 s, so the cells of a Bright at 0 go once the last note has died away
static void fm_silent(double seconds) {
    double        release = tp_release_t60_s((int32_t)lround(panel_value(kFmAmpRelease) * RELEASE_PERSIST_MAX));
    tHakenMessage m;

    if ((gBrightLeaving == 0) || (seconds < release + SILENT_S)) {
        return;
    }
    haken_message_clear(&m);

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        if (gBrightLeaving & (1u << (op - 1))) {
            bright_cell_write(&m, op, false);
        }
    }

    haken_macro(&m, MACRO_LAYOUT, layout_word());
    haken_midi_send(&m);
    gBrightLeaving = 0;
}

static void control_messages(tHakenMessage * m, uint32_t id, double v) {
    if ((id >= kFmOp1Ratio) && (id <= kFmOp4Bright)) {
        uint32_t op    = 1 + ((id - kFmOp1Ratio) / 4);
        uint32_t field = (id - kFmOp1Ratio) % 4;

        if ((field == kFmRatio) || (field == kFmFine)) {
            haken_macro(m, MACRO_RATIO(op), ratio_of(op) / RATIO_SPAN);
        } else if (field == kFmLevel) {
            haken_macro(m, level_macro(op), v);
        } else {
            haken_macro(m, MACRO_BRIGHT(op), v);
            bright_cell(m, op);
        }
        return;
    }

    switch (id) {
        case kFmIndex:      haken_macro(m, MACRO_INDEX, v);
            break;
        case kFmFeedback:   haken_macro(m, MACRO_FEEDBACK, v);
            break;
        case kFmMod:        haken_macro(m, MACRO_MOD, v);
            break;
        case kFmEnvAmount:  haken_macro(m, MACRO_ENV_AMOUNT, v);
            break;
        case kFmAmpAttack:  haken_macro(m, MACRO_AMP_ATTACK, tp_rate_macro(v));
            break;
        case kFmAmpDecay:   haken_macro(m, MACRO_AMP_DECAY, tp_rate_macro(v));
            break;
        case kFmAmpSustain: haken_macro(m, MACRO_AMP_DECAY_DEPTH, 1.0 - v);
            break;
        case kFmAmpRelease: haken_macro(m, MACRO_AMP_RELEASE, v);
            break;
        case kFmModAttack:  haken_macro(m, MACRO_MOD_ATTACK, tp_rate_macro(v));
            break;
        case kFmModDecay:   haken_macro(m, MACRO_MOD_DECAY, tp_rate_macro(v));
            break;
        case kFmModSustain: haken_macro(m, MACRO_MOD_DECAY_DEPTH, 1.0 - v);
            break;
        case kFmModRelease: haken_macro(m, MACRO_MOD_RELEASE, v);
            break;
        case kFmAmpCurve:
            haken_formula_poke(m, FORM(R_AMP_ATTACK), kIdShapeW, curve_shape(kFmAmpCurve));
            haken_formula_poke(m, FORM(R_AMP), kIdShapeW, curve_shape(kFmAmpCurve));
            break;
        case kFmModCurve:
            haken_formula_poke(m, FORM(R_MOD_ATTACK), kIdShapeW, curve_shape(kFmModCurve));
            haken_formula_poke(m, FORM(R_MOD_ENV), kIdShapeW, curve_shape(kFmModCurve));
            break;
        case kFmTouchLevel:       tp_hold_poke(FORM(R_AMP_GATE), eTpHeldTouch, tp_touch_floor(v));
            break;
        case kFmTouchSensitivity: tp_hold_poke(FORM(R_AMP_GATE), eTpHeldTouchEnd, tp_touch_end(v));
            break;
        case kFmTouchCurve:       tp_hold_poke(FORM(R_AMP_GATE), eTpHeldTouchCurve, tp_touch_curve(v));
            break;
        case kFmGlide:

            for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
                tp_hold_poke(FORM(R_PITCH1 + op - 1), eTpHeldInterp, tp_glide_interp(v));
            }

            break;
        case kFmPlayMode:
        case kFmMonoMode:
        case kFmMonoPriority:
        case kFmPolyphony:  play_mode(m);
            break;
        case kFmPreGain:    haken_cc(m, kHakenCh1, CC_PRE, (uint8_t)tp_step(v, 127));
            break;
        case kFmPostGain:   haken_cc(m, kHakenCh1, CC_POST, (uint8_t)tp_step(v, 127));
            break;
        case kFmVolume:     haken_cc(m, kHakenCh1, CC_VOLUME, (uint8_t)tp_step(v, 127));
            break;
        default:            break;
    }
}

// notes §8: the values the formulas do not carry - everything but the algorithm, curves, key depth and glide
static bool value_control(uint32_t id) {
    return (id != kFmAlgorithm) && (id != kFmAmpCurve) && (id != kFmModCurve) && (id != kFmTouchLevel) && (id != kFmTouchSensitivity)
           && (id != kFmTouchCurve) && (id != kFmGlide) && (id != kFmMonoMode) && (id != kFmMonoPriority) && (id != kFmPolyphony);
}

static void value_messages(tHakenMessage * m) {
    for (uint32_t id = kFmFirstControl; id < kFmControlEnd; id++) {
        if (value_control(id)) {
            control_messages(m, id, panel_value(id));
        }
    }

    haken_macro(m, MACRO_LAYOUT, layout_word());
}

static void fm_send_values(void) {
    static tHakenMessage m;

    haken_message_clear(&m);
    value_messages(&m);
    haken_midi_send(&m);
}

// subtractive.c notes §25: the knobs' names, category and author, as factory presets write them
#define FM_MACRO_NAMES \
   "i=Index_modIndex ii=Feedback_feedback iii=EnvAmt_envAmt iv=Release_release g1=Op2_level g2=Mod_modulation\nC=CL_SY\nA=Osmoser"

// notes §7: the formulas, the oscillators, the plain cells paced, the values, then the routing cells last
static void fm_send_template(void) {
    static tHakenMessage m;

    gBrightLeaving = 0;
    lay_out(algorithm_of_panel(), bright_mask_of_panel());
    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatClear);
    haken_midi_send(&m);
    haken_message_clear(&m);

    send_formulas();   // notes §7: straight after the clear
    structural_pokes(&m);
    haken_midi_send(&m);
    haken_message_clear(&m);
    haken_midi_pause(TYPES_PAUSE_MS);

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (!gCells[i].routing) {
            paced_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula, TEMPLATE_CELL_PAUSE_MS);
        }
    }

    value_messages(&m);

    static const uint8_t kOff[] = {19, 25, 85, 93};   // subtractive.c notes §60: AudIn, RoundRate, EqMix, CoThMix

    for (uint32_t k = 0; k < COUNT(kOff); k++) {
        haken_cc(&m, kHakenCh1, kOff[k], 0);
    }

    haken_text_stream(&m, kHakenStreamText, FM_MACRO_NAMES);
    haken_text_stream(&m, kHakenStreamName, FM_PRESET_NAME);

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (gCells[i].routing) {
            haken_matrix_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula);
        }
    }

    haken_midi_send(&m);
}

static bool expected_cell(uint32_t row, uint32_t column) {
    for (uint32_t i = 0; i < gCellCount; i++) {
        if ((gCells[i].row == row) && (gCells[i].column == column)) {
            return true;
        }
    }

    return false;
}

// subtractive.c notes §28: a cell that is not the layout's cleared, the settings and cells that differ mended
static void fm_send_missing(const tHakenPreset * p) {
    static tHakenMessage m;

    haken_message_clear(&m);

    for (uint32_t r = 0; r < HAKEN_ROWS; r++) {
        for (uint32_t c = 0; c < HAKEN_COLUMNS; c++) {
            if ((p->matrix[r][c] != 0) && !expected_cell(r, c)) {
                paced_cell(&m, (uint8_t)r, (uint8_t)c, 0, MEND_CELL_PAUSE_MS);
            }
        }
    }

    if (!structural_ok(p)) {
        structural_pokes(&m);
        haken_midi_send(&m);
        haken_message_clear(&m);
        haken_midi_pause(BANK_PAUSE_MS);
    }

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (!gCells[i].routing && (p->matrix[gCells[i].row][gCells[i].column] != gCells[i].formula)) {
            paced_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula, MEND_CELL_PAUSE_MS);
        }
    }

    value_messages(&m);
    haken_midi_send(&m);
    haken_message_clear(&m);

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (gCells[i].routing && (p->matrix[gCells[i].row][gCells[i].column] != gCells[i].formula)) {
            haken_matrix_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula);
            haken_midi_send(&m);
            haken_message_clear(&m);
            haken_midi_pause(REWIRE_PAUSE_MS);
        }
    }
}

// notes §2: another algorithm - the level formulas rewritten where they change, then the cells mended
static void fm_change_layout(const tHakenPreset * p) {
    static tHakenMessage m;

    lay_out(algorithm_of_panel(), bright_mask_of_panel() | gBrightLeaving);
    haken_formula_skip_unchanged(true);
    haken_message_clear(&m);
    level_formulas(&m);
    haken_midi_send(&m);
    haken_formula_skip_unchanged(false);
    fm_send_missing(p);
}

static void fm_changed(uint32_t id, double normalized) {
    tHakenMessage m;

    ensure_laid_out();

    if (id == kFmAlgorithm) {   // notes §2: a new layout
        gLayoutChanged = true;
        return;
    }
    haken_message_clear(&m);
    control_messages(&m, id, normalized);
    haken_midi_send(&m);
}

void fm_set_algorithm(uint32_t algorithm) {
    panel_set_value(kFmAlgorithm, (double)((algorithm < COUNT(kAlgorithms)) ? algorithm : 0) / (COUNT(kAlgorithms) - 1));
    gLayoutChanged = true;
}

static bool fm_take_layout_change(void) {
    bool changed = gLayoutChanged;

    gLayoutChanged = false;
    return changed;
}

static void fm_tick(void) {
    tp_send_held();
}

// ---------------------------------------------------------------- text

static void time_text(double seconds, char * out, size_t size) {
    if (seconds < 1.0) {
        snprintf(out, size, "%d ms", (int)lround(seconds * 1000.0));
    } else {
        snprintf(out, size, "%.2f s", seconds);
    }
}

static bool fm_text(uint32_t id, double v, char * out, size_t size) {
    if ((id >= kFmOp1Ratio) && (id <= kFmOp4Bright)) {
        uint32_t field = (id - kFmOp1Ratio) % 4;

        if (field == kFmFine) {
            snprintf(out, size, "%+d c", (int)lround((v - 0.5) * 2.0 * FINE_CENTS));
            return true;
        }

        if ((field == kFmLevel) || (field == kFmBright)) {
            snprintf(out, size, "%d%%", (int)lround(v * 100.0));
            return true;
        }
        return false;
    }

    switch (id) {
        case kFmIndex:
        case kFmMod:
        case kFmFeedback:
        case kFmEnvAmount:
        case kFmAmpSustain:
        case kFmModSustain:
        case kFmTouchLevel:
        case kFmGlide:
            snprintf(out, size, "%d%%", (int)lround(v * 100.0));
            return true;

        case kFmAmpAttack:
        case kFmAmpDecay:
        case kFmModAttack:
        case kFmModDecay:
            time_text(tp_env_time_s(v), out, size);
            return true;

        case kFmAmpRelease:
        case kFmModRelease:
            time_text(tp_release_t60_s((int32_t)lround(v * RELEASE_PERSIST_MAX)), out, size);
            return true;

        case kFmTouchSensitivity:
            snprintf(out, size, "full at %d%%", (int)lround(100.0 * tp_touch_end(v) / 12.0));
            return true;

        case kFmPreGain:
        case kFmPostGain:
        case kFmVolume:
            snprintf(out, size, "%d", tp_step(v, 127));
            return true;

        default:
            return false;
    }
}

static double env_view_value(uint32_t id, void * user) {
    (void)user;
    return panel_value(id);
}

static double env_view_seconds(uint32_t id, double normalized, void * user) {
    (void)user;

    if ((id == kFmAmpRelease) || (id == kFmModRelease)) {
        return tp_release_t60_s((int32_t)lround(normalized * RELEASE_PERSIST_MAX));
    }
    return tp_env_time_s(normalized);
}

static int32_t env_view_steps(uint32_t id, void * user) {
    (void)user;
    return ((id == kFmAmpSustain) || (id == kFmModSustain) || (id == kFmAmpRelease) || (id == kFmModRelease)) ? 100 : 1000;
}

static const tEnvValues kFmEnvValues = {env_view_value, env_view_seconds, NULL, env_view_steps, NULL};

// ---------------------------------------------------------------- recognising and reading back

static const char *     gMismatch    = "";

static const char * fm_mismatch(void) {
    return gMismatch;
}

static bool layout_matches(const tHakenPreset * p) {
    static char text[96];
    uint32_t    used = 0;

    for (uint32_t r = 0; r < HAKEN_ROWS; r++) {
        for (uint32_t c = 0; c < HAKEN_COLUMNS; c++) {
            used += (p->matrix[r][c] != 0) ? 1u : 0u;
        }
    }

    if (used != gCellCount) {
        snprintf(text, sizeof(text), "%u matrix cells where algorithm %u has %u", (unsigned)used, (unsigned)(gAlgorithm + 1), (unsigned)gCellCount);
        gMismatch = text;
        return false;
    }

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (p->matrix[gCells[i].row][gCells[i].column] != gCells[i].formula) {
            snprintf(text, sizeof(text), "row %u column %u holds %u, not %u", gCells[i].row, gCells[i].column, p->matrix[gCells[i].row][gCells[i].column],
                     gCells[i].formula);
            gMismatch = text;
            return false;
        }
    }

    if (!structural_ok(p)) {
        gMismatch = "the oscillator or SG types";
        return false;
    }
    return true;
}

static bool fm_matches_intended(const tHakenPreset * p) {
    lay_out(algorithm_of_panel(), bright_mask_of_panel() | gBrightLeaving);
    return layout_matches(p);
}

// notes §2: m48 names the algorithm; every cell of it must be there
static bool fm_matches(const tHakenPreset * p) {
    long     word = lround(p->macro[MACRO_LAYOUT] * 0x2000);
    uint32_t keep = gAlgorithm, keepMask = gBrightMask;
    bool     laid = gLaidOut;

    if ((word < FM_LAYOUT_BASE) || (word >= (FM_LAYOUT_BASE + FM_LAYOUT_WORDS))) {
        gMismatch      = "no FM layout description (m48)";
        gBrightLeaving = 0;
        return false;
    }
    lay_out((uint32_t)(word - FM_LAYOUT_BASE) % 8, (uint32_t)(word - FM_LAYOUT_BASE) / 8);

    if (layout_matches(p)) {
        gBrightLeaving &= gBrightMask;
        return true;
    }
    gBrightLeaving = 0;
    lay_out(keep, keepMask);
    gLaidOut       = laid;
    return false;
}

// notes §4: the nearest ratio on the list, and the rest as fine tune
static void read_ratio(uint32_t op, double macro) {
    double actual = macro * RATIO_SPAN;
    int    best   = 0;
    double cents  = 0.0;

    if (actual <= 0.0) {
        return;
    }

    for (uint32_t k = 0; k < COUNT(kRatioValues); k++) {
        double c = 1200.0 * log2(actual / kRatioValues[k]);

        if ((k == 0) || (fabs(c) < fabs(cents))) {
            best  = (int)k;
            cents = c;
        }
    }

    tp_set_choice(FM_OP_CONTROL(op, kFmRatio), best, COUNT(kRatios) - 1);
    panel_set_value(FM_OP_CONTROL(op, kFmFine), tp_clamp01(0.5 + (cents / (2.0 * FINE_CENTS))));
}

static void fm_read_back(const tHakenPreset * p) {
    panel_set_value(kFmAlgorithm, (double)gAlgorithm / (COUNT(kAlgorithms) - 1));

    for (uint32_t op = 1; op <= FM_OPERATORS; op++) {
        read_ratio(op, p->macro[MACRO_RATIO(op)]);
        panel_set_value(FM_OP_CONTROL(op, kFmLevel), tp_clamp01(p->macro[level_macro(op)]));
        panel_set_value(FM_OP_CONTROL(op, kFmBright), (gBrightMask & (1u << (op - 1))) ? tp_clamp01(p->macro[MACRO_BRIGHT(op)]) : 0.0);
    }

    panel_set_value(kFmIndex, tp_clamp01(p->macro[MACRO_INDEX]));
    panel_set_value(kFmFeedback, tp_clamp01(p->macro[MACRO_FEEDBACK]));
    panel_set_value(kFmMod, tp_clamp01(p->macro[MACRO_MOD]));
    panel_set_value(kFmEnvAmount, tp_clamp01(p->macro[MACRO_ENV_AMOUNT]));
    panel_set_value(kFmAmpAttack, tp_time_from_rate_macro(p->macro[MACRO_AMP_ATTACK]));
    panel_set_value(kFmAmpDecay, tp_time_from_rate_macro(p->macro[MACRO_AMP_DECAY]));
    panel_set_value(kFmAmpSustain, tp_clamp01(1.0 - p->macro[MACRO_AMP_DECAY_DEPTH]));
    panel_set_value(kFmAmpRelease, tp_clamp01(p->macro[MACRO_AMP_RELEASE]));
    panel_set_value(kFmModAttack, tp_time_from_rate_macro(p->macro[MACRO_MOD_ATTACK]));
    panel_set_value(kFmModDecay, tp_time_from_rate_macro(p->macro[MACRO_MOD_DECAY]));
    panel_set_value(kFmModSustain, tp_clamp01(1.0 - p->macro[MACRO_MOD_DECAY_DEPTH]));
    panel_set_value(kFmModRelease, tp_clamp01(p->macro[MACRO_MOD_RELEASE]));

    if (p->matPoke[MAT_POKE_POLY] > 1) {
        int best = 0;

        for (uint32_t k = 0; k < COUNT(kPolyphonyIds); k++) {
            if (abs(kPolyphonyIds[k] - p->matPoke[MAT_POKE_POLY]) < abs(kPolyphonyIds[best] - p->matPoke[MAT_POKE_POLY])) {
                best = (int)k;
            }
        }

        tp_set_choice(kFmPolyphony, best, COUNT(kPolyphonyIds) - 1);
    }
    panel_set_value(kFmPlayMode, (p->matPoke[MAT_POKE_POLY] == 1) ? 1.0 : 0.0);
    uint8_t monoFunc = p->matPoke[MAT_POKE_MONO_FUNC];

    if ((monoFunc >= 3) && (monoFunc <= 8)) {
        tp_set_choice(kFmMonoMode, (monoFunc - 3) % 3, COUNT(kMonoModes) - 1);
        tp_set_choice(kFmMonoPriority, (monoFunc - 3) / 3, 1);
    }
    panel_set_value(kFmPreGain, p->ch1[CC_PRE] / 127.0);
    panel_set_value(kFmPostGain, p->ch1[CC_POST] / 127.0);
}

static uint32_t fm_layout_formulas(uint8_t * out) {
    for (uint32_t r = 0; r < kRoleCount; r++) {
        out[r] = FORM(r);
    }

    return kRoleCount;
}

static uint32_t fm_formula_list(uint8_t * out) {
    out[0] = FORM(R_AMP_GATE);
    out[1] = FORM(R_PITCH1);
    out[2] = FORM(R_AMP_ATTACK);
    out[3] = FORM(R_MOD_ATTACK);
    return 4;
}

static bool fm_formulas_complete(const tHakenPreset * p) {
    uint8_t  formulas[HAKEN_FORMULAS];
    uint32_t count = fm_formula_list(formulas);

    for (uint32_t i = 0; i < count; i++) {
        if (!p->formulaRead[formulas[i]]) {
            return false;
        }
    }

    return true;
}

static void fm_read_back_formulas(const tHakenPreset * p) {
    const uint8_t * gate = p->formula[FORM(R_AMP_GATE)];

    if (p->formulaRead[FORM(R_AMP_GATE)]) {
        panel_set_value(kFmTouchLevel, tp_clamp01(1.0 - (gate[kIdVBegZ] / 100.0)));
        panel_set_value(kFmTouchSensitivity, tp_clamp01((12.0 - gate[kIdHEndZ]) / 9.0));
        tp_set_choice(kFmTouchCurve, tp_index_of(kTpTouchCurveIds, 3, gate[kIdTransZ]), 2);
    }

    if (p->formulaRead[FORM(R_PITCH1)]) {
        int32_t interp = p->formula[FORM(R_PITCH1)][kIdInterp];

        panel_set_value(kFmGlide, tp_clamp01((double)(interp - GLIDE_INTERP_MIN) / (100 - GLIDE_INTERP_MIN)));
    }

    if (p->formulaRead[FORM(R_AMP_ATTACK)]) {
        tp_set_choice(kFmAmpCurve, tp_index_of(kCurveIds, COUNT(kCurveIds), p->formula[FORM(R_AMP_ATTACK)][kIdShapeW]), COUNT(kCurveIds) - 1);
    }

    if (p->formulaRead[FORM(R_MOD_ATTACK)]) {
        tp_set_choice(kFmModCurve, tp_index_of(kCurveIds, COUNT(kCurveIds), p->formula[FORM(R_MOD_ATTACK)][kIdShapeW]), COUNT(kCurveIds) - 1);
    }
}

// the algorithm names for the panel's list
__attribute__((constructor)) static void name_algorithms(void) {
    for (uint32_t k = 0; k < COUNT(kAlgorithms); k++) {
        kAlgorithmNames[k] = kAlgorithms[k].name;
    }
}

const tTemplate kFmTemplate = {
    .name             = "FM",
    .article          = "an",
    .firstControl     = kFmFirstControl,
    .controlCount     = kFmControlEnd - kFmFirstControl,
    .sendTemplate     = fm_send_template,
    .sendMissing      = fm_send_missing,
    .changeLayout     = fm_change_layout,
    .sendValues       = fm_send_values,
    .matches          = fm_matches,
    .matchesIntended  = fm_matches_intended,
    .mismatch         = fm_mismatch,
    .readBack         = fm_read_back,
    .readBackFormulas = fm_read_back_formulas,
    .formulasComplete = fm_formulas_complete,
    .layoutFormulas   = fm_layout_formulas,
    .formulaList      = fm_formula_list,
    .takeLayoutChange = fm_take_layout_change,
    .tick             = fm_tick,
    .silent           = fm_silent,
    .changed          = fm_changed,
    .text             = fm_text,
    .envelope         = &kFmEnvValues,
};
