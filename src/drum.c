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
// Notes: Docs/code-notes/drum.c.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "drum.h"
#include "hakenProtocol.h"
#include "hakenMidi.h"
#include "templateParts.h"
#include "synthlibDefs.h"

#define COUNT(a)    (sizeof(a) / sizeof((a)[0]))

// notes §1: a BiqBank in bank A struck by filtered noise from Osc/Filter bank 1; formulas are fixed roles
enum {
    R_PITCH = 0,
    R_SWEEP,
    R_SWEEP_ENV,
    R_SWEEP_RATE,
    R_SPREAD,
    R_INHARM,
    R_DECAY,
    R_TONE,
    R_RING,
    R_BODY,
    R_TOUCH,
    R_STRIKE_ENV,
    R_STRIKE_RATE,
    R_STRIKE,
    R_STRIKE_TONE,
    R_NOISE_ENV,
    R_NOISE_RATE,
    R_NOISE,
    kRoleCount
};

#define FORM(role)    ((uint8_t)((role) + 1))   // A is role 0

// notes §3: i..vi are the Osmose's own knobs
#define MACRO_DECAY             (1)    // i
#define MACRO_TONE              (2)    // ii
#define MACRO_SWEEP             (3)    // iii
#define MACRO_SPREAD            (4)    // iv
#define MACRO_NOISE             (5)    // v
#define MACRO_STRIKE            (6)    // vi, the mod slider's
#define MACRO_TUNE              (7)    // the ratio to the key, over TUNE_SPAN
#define MACRO_INHARM            (8)
#define MACRO_RING              (9)
#define MACRO_BODY              (10)
#define MACRO_STRIKE_RATE       (11)
#define MACRO_STRIKE_TONE       (12)
#define MACRO_SWEEP_RATE        (13)
#define MACRO_NOISE_RATE        (14)
#define MACRO_LAYOUT            (48)   // notes §2
#define DRUM_LAYOUT_WORD        (0x1800)

#define SG_STRIKE_SWEEP         (1)    // notes §7: dual SGs, a and b, triggered by the touch alone
#define SG_NOISE                (2)
#define SG_TYPE_DUAL            (3)
#define W_SG1B                  (7)    // wSg1b
#define SHAPE_STEEP_DOWN        (9)    // wSteepDn

#define TUNE_SPAN               (16.0) // notes §4: as fm.c's ratio
#define TUNE_SEMITONES          (36.0)
#define SWEEP_SEMITONES         (24.0)
#define SWEEP_MAX               (3.0)  // 1 + 3 is two octaves
#define SPREAD_MIN              (0.25) // notes §6: 1 is harmonic; 0.6 near a membrane's first modes
#define SPREAD_MAX              (2.0)
#define DECAY_MIN_S             (0.02) // notes §5: the ring's T60, from B
#define DECAY_MAX_S             (8.0)
#define DECAY_REF_S             (2.7)  // T60 at B = 0.5, 262 Hz
#define DECAY_REF_B             (0.5)
#define DECAY_DECADES_PER_B     (5.0)
#define TONE_SA_MAX             (3.0)  // notes §6: 0 bright, 3 the fundamental alone
#define RING_SB_MAX             (0.3)  // notes §6: past it only the fundamental rings
#define SPREAD_DEFAULT          (0.6)
#define STRIKE_MIN_S            (0.001)
#define STRIKE_MAX_S            (0.03)
#define STRIKE_RATE_MAX_HZ      (1000.0)
#define STRIKE_TONE_MIN_KHZ     (0.2)
#define STRIKE_TONE_MAX_KHZ     (16.0)
#define TOUCH_INTERP            (4)

#define MAT_POKE_POLY           (39)
#define MAT_POKE_EXPANDABLE     (11)
#define MAT_POKE_NO_RECIRC      (15)
#define MAT_POKE_PEDAL2         (53)
#define MAT_POKE_BQ_EXT_A       (70)   // 0..5: 8..48 modes
#define MAT_POKE_COL_MODE_A1    (95)
#define MAT_POKE_COL_MODE_A2    (97)
#define MODES_16                (1)
#define BANK_BIQ                (0)
#define DEFLATE_DEFAULT         (1)
#define STREAM_BIQSIN_POKE      (25)
#define CC_MACRO_VI             (17)
#define CC_POST                 (18)
#define CC_PRE                  (26)
#define CC_VOLUME               (7)

// notes §6: BiqSin property ids (bank A) and the columns 3..8 they are put on
#define Q_SF                    (1)
#define Q_QF                    (2)
#define Q_B                     (3)
#define Q_R                     (4)
#define Q_C                     (5)
#define Q_SB                    (6)
#define Q_QB                    (7)
#define Q_SA                    (8)
#define Q_F1                    (9)
#define Q_PEAK_B1               (12)   // the three spectral peaks: widths 12-14, amplitudes 15-17
#define Q_PEAK_A3               (17)
#define Q_SEL3                  (18)
#define Q_NEUTRAL_R             (50)   // -1..1 as 0..100
#define Q_NEUTRAL_PEAK          (50)   // an amplitude of 0: notes §6

static const uint8_t       kColumnProps[]    = {Q_SF, Q_QF, Q_B, Q_SA, Q_SB, 0};   // columns 3..8
#define BIQ_COLUMN(k)    ((uint8_t)(kHakenColBankA1 + 2 + (k)))                    // k = 0 for column 3
#define BIQ_F_COLUMN              ((uint8_t)(kHakenColBankA1 + 1))
#define BIQ_IN_COLUMN             ((uint8_t)kHakenColBankA1)

#define TYPES_PAUSE_MS            (100.0)    // fm.c notes §7
#define BANK_PAUSE_MS             (500.0)
#define TEMPLATE_CELL_PAUSE_MS    (30.0)
#define MEND_CELL_PAUSE_MS        (300.0)
#define REWIRE_PAUSE_MS           (800.0)

static const char *const   kTouchCurves[]    = {"SOFT", "LINEAR", "HARD"};
static const char *const   kPolyphonies[]    = {"2", "3", "4", "6", "8"};
static const uint8_t       kPolyphonyIds[]   = {2, 3, 4, 6, 8};

static const tPanelControl kBody[]           = {
    {kDrumTune,      "Tune",   ePanelDial,   72, NULL,                                       0.5 - (12.0 / 72.0)},
    {kDrumSpread,    "Spread", ePanelDial,  175, NULL, (SPREAD_DEFAULT - SPREAD_MIN) / (SPREAD_MAX - SPREAD_MIN)},
    {kDrumInharm,    "Inharm", ePanelDial,  100, NULL,                                                       0.0},
    {kDrumDecay,     "Decay",  ePanelDial, 1000, NULL,                                                      0.45},
    {kDrumTone,      "Tone",   ePanelDial,  100, NULL,                                                       0.6},
    {kDrumRing,      "Ring",   ePanelDial,  100, NULL,                                                       0.5},
    {kDrumBodyLevel, "Level",  ePanelDial,  100, NULL,                                                       0.8},
};

static const tPanelControl kStrike[]         = {
    {kDrumStrike,       "Strike (vi)", ePanelDial, 100, NULL, 0.8},
    {kDrumStrikeLength, "Length",      ePanelDial, 100, NULL, 0.3},
    {kDrumStrikeTone,   "Tone",        ePanelDial, 100, NULL, 0.6},
};

static const tPanelControl kSweep[]          = {
    {kDrumSweep,     "Amount", ePanelDial,   48, NULL, 0.25},
    {kDrumSweepTime, "Time",   ePanelDial, 1000, NULL, 0.25},
};

static const tPanelControl kNoise[]          = {
    {kDrumNoise,      "Level", ePanelDial,  100, NULL, 0.0},
    {kDrumNoiseDecay, "Decay", ePanelDial, 1000, NULL, 0.3},
};

static const tPanelControl kTouch[]          = {
    {kDrumTouchLevel,       "Level",       ePanelDial,   100, NULL,         0.0},
    {kDrumTouchSensitivity, "Sensitivity", ePanelDial,     9, NULL,         0.0},
    {kDrumTouchCurve,       "Curve",       ePanelChoice,   2, kTouchCurves, 0.0},
};

static const tPanelControl kPlay[]           = {
    {kDrumPolyphony, "Voices", ePanelChoice, COUNT(kPolyphonies) - 1, kPolyphonies, 2.0 / (COUNT(kPolyphonies) - 1)},
};

static const tPanelControl kOutput[]         = {
    {kDrumPreGain,  "Pre",    ePanelDial, 127, NULL,  52.0 / 127.0},  // subtractive.c notes §7
    {kDrumPostGain, "Post",   ePanelDial, 127, NULL, 100.0 / 127.0},
    {kDrumVolume,   "Volume", ePanelDial, 127, NULL,           1.0},
};

static const tPanelSection kDrumSections[]   = {
    {"STRIKE", {0.95, 0.55, 0.25}, kStrike, COUNT(kStrike)},
    {"BODY",   {0.95, 0.75, 0.30}, kBody,   COUNT(kBody)  },
    {"SWEEP",  {0.55, 0.80, 0.85}, kSweep,  COUNT(kSweep) },
    {"NOISE",  {0.85, 0.75, 0.25}, kNoise,  COUNT(kNoise) },
};

static const tPanelSection kGlobalSections[] = {
    {"KEY DEPTH", RGB_SECTION_CONTROL, kTouch,  COUNT(kTouch) },
    {"PLAY",      RGB_SECTION_PLAY,    kPlay,   COUNT(kPlay)  },
    {"OUTPUT",    RGB_SECTION_OUTPUT,  kOutput, COUNT(kOutput)},
};

const tPanelPage           kDrumPages[]      = {
    {"DRUM",   kDrumSections,   COUNT(kDrumSections),   NULL},
    {"GLOBAL", kGlobalSections, COUNT(kGlobalSections), NULL},
};

const uint32_t             kDrumPageCount    = COUNT(kDrumPages);

static bool                gLaidOut;

// ---------------------------------------------------------------- what the controls mean

static double tune_semitones(double v) {
    return (v - 0.5) * 2.0 * TUNE_SEMITONES;
}

static double sweep_semitones(double v) {
    return v * SWEEP_SEMITONES;
}

static double spread_of(double v) {
    return SPREAD_MIN + (v * (SPREAD_MAX - SPREAD_MIN));
}

static double decay_seconds(double v) {
    return DECAY_MIN_S * pow(DECAY_MAX_S / DECAY_MIN_S, v);
}

// notes §5: measured, the T60 falls a decade for every 0.2 of B
static double bandwidth_of(double v) {
    return DECAY_REF_B - (log10(decay_seconds(v) / DECAY_REF_S) / DECAY_DECADES_PER_B);
}

static double decay_from_bandwidth(double b) {
    double seconds = DECAY_REF_S * pow(10.0, -DECAY_DECADES_PER_B * (b - DECAY_REF_B));

    return (seconds > 0.0) ? tp_clamp01(log(seconds / DECAY_MIN_S) / log(DECAY_MAX_S / DECAY_MIN_S)) : 0.0;
}

static double strike_seconds(double v) {
    return STRIKE_MIN_S * pow(STRIKE_MAX_S / STRIKE_MIN_S, v);
}

static double strike_tone_khz(double v) {
    return STRIKE_TONE_MIN_KHZ * pow(STRIKE_TONE_MAX_KHZ / STRIKE_TONE_MIN_KHZ, v);
}

// ---------------------------------------------------------------- formulas

static void send_formulas(void) {
    static tHakenMessage m;
    const uint8_t        sgStrike = (uint8_t)(SG_FIRST + SG_STRIKE_SWEEP - 1);
    const uint8_t        sgSweep  = (uint8_t)(W_SG1B + SG_STRIKE_SWEEP - 1);
    const uint8_t        sgNoise  = (uint8_t)(SG_FIRST + SG_NOISE - 1);

    haken_message_clear(&m);
    tp_pitch_formula(&m, FORM(R_PITCH), ANC_FORMULA(FORM(R_SWEEP)), MACRO_TUNE, TOUCH_INTERP);   // notes §4
    tp_scaled_formula(&m, FORM(R_SWEEP), (tScaledFormula){MULT_10, 0, 30, MACRO_SWEEP, ANC_MUL, ANC_FORMULA(FORM(R_SWEEP_ENV)), ANC_ADD, ANC_ONE});
    tp_env_formula(&m, FORM(R_SWEEP_ENV), (tEnvFormula){sgSweep, SHAPE_STEEP_DOWN, MULT_1, ANC_NONE, ANC_NONE, 0});
    tp_macro_formula(&m, FORM(R_SWEEP_RATE), MULT_100, MACRO_SWEEP_RATE);
    tp_scaled_formula(&m, FORM(R_SPREAD), (tScaledFormula){MULT_10, 0, 20, MACRO_SPREAD, ANC_NONE, ANC_NONE});   // notes §6
    tp_scaled_formula(&m, FORM(R_INHARM), (tScaledFormula){MULT_0P1, 0, HEIGHT_ONE, MACRO_INHARM, ANC_NONE, ANC_NONE});
    tp_scaled_formula(&m, FORM(R_DECAY), (tScaledFormula){MULT_10, 0, 20, MACRO_DECAY, ANC_NONE, ANC_NONE});
    tp_scaled_formula(&m, FORM(R_TONE), (tScaledFormula){MULT_10, 0, 30, MACRO_TONE, ANC_NONE, ANC_NONE});
    tp_scaled_formula(&m, FORM(R_RING), (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_RING, ANC_NONE, ANC_NONE});
    haken_midi_send(&m);   // in batches under HAKEN_MESSAGE_MAX
    haken_message_clear(&m);
    tp_scaled_formula(&m, FORM(R_BODY), (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_BODY, ANC_NONE, ANC_NONE});
    tp_amp_gate_formula(&m, FORM(R_TOUCH), panel_value(kDrumTouchLevel), panel_value(kDrumTouchSensitivity), panel_value(kDrumTouchCurve), TOUCH_INTERP);
    tp_env_formula(&m, FORM(R_STRIKE_ENV), (tEnvFormula){sgStrike, SHAPE_STEEP_DOWN, MULT_1, ANC_NONE, ANC_NONE, 0});
    tp_macro_formula(&m, FORM(R_STRIKE_RATE), MULT_1000, MACRO_STRIKE_RATE);
    tp_scaled_formula(&m, FORM(R_STRIKE), (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_STRIKE, ANC_MUL, ANC_FORMULA(FORM(R_STRIKE_ENV)), ANC_MUL,
                                                           ANC_FORMULA(FORM(R_TOUCH))});
    tp_scaled_formula(&m, FORM(R_STRIKE_TONE), (tScaledFormula){MULT_100, 0, 16, MACRO_STRIKE_TONE, ANC_NONE, ANC_NONE});
    haken_midi_send(&m);
    haken_message_clear(&m);
    tp_env_formula(&m, FORM(R_NOISE_ENV), (tEnvFormula){sgNoise, SHAPE_STEEP_DOWN, MULT_1, ANC_NONE, ANC_NONE, 0});
    tp_macro_formula(&m, FORM(R_NOISE_RATE), MULT_100, MACRO_NOISE_RATE);
    tp_scaled_formula(&m, FORM(R_NOISE), (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_NOISE, ANC_MUL, ANC_FORMULA(FORM(R_NOISE_ENV)), ANC_MUL,
                                                          ANC_FORMULA(FORM(R_TOUCH))});
    haken_midi_send(&m);
    haken_message_clear(&m);
}

// ---------------------------------------------------------------- the matrix

typedef struct {
    uint8_t row, column, formula;
    bool    routing;              // fm.c notes §7: audio into a bank or the output - last, paced
} tCell;

#define MAX_CELLS    (32)

static tCell    gCells[MAX_CELLS];
static uint32_t gCellCount;

static void add_cell(uint8_t row, uint8_t column, uint8_t formula, bool routing) {
    if (gCellCount < MAX_CELLS) {
        gCells[gCellCount++] = (tCell){
            row, column, formula, routing
        };
    }
}

// notes §1: one layout
static void lay_out(void) {
    static const uint8_t kColumnRoles[] = {R_SPREAD, R_INHARM, R_DECAY, R_TONE, R_RING};
    const uint8_t        noiseRow       = (uint8_t)kHakenRowOscFil1;

    gLaidOut   = true;
    gCellCount = 0;
    add_cell(kHakenRowDirect1, BIQ_F_COLUMN, FORM(R_PITCH), false);

    for (uint32_t k = 0; k < COUNT(kColumnRoles); k++) {
        add_cell(kHakenRowDirect1, BIQ_COLUMN(k), FORM(kColumnRoles[k]), false);
    }

    add_cell(kHakenRowDirect1, (uint8_t)HAKEN_OSCFIL_F_COLUMN(1), FORM(R_STRIKE_TONE), false);
    add_cell(kHakenRowDirect1, (uint8_t)HAKEN_OSCFIL_B_COLUMN(1), kHakenMatOne, false);        // notes §8: B 0 self-oscillates
    add_cell(kHakenRowDirect1, HAKEN_SG_F_COLUMN(SG_STRIKE_SWEEP), FORM(R_STRIKE_RATE), false);
    add_cell(kHakenRowDirect1, HAKEN_SG_T_COLUMN(SG_STRIKE_SWEEP), FORM(R_SWEEP_RATE), false); // a dual SG's T is Fb
    add_cell(kHakenRowDirect1, HAKEN_SG_F_COLUMN(SG_NOISE), FORM(R_NOISE_RATE), false);
    add_cell(kHakenRowNoise, (uint8_t)HAKEN_OSCFIL_IN_COLUMN(1), kHakenMatOne, false);
    add_cell(noiseRow, BIQ_IN_COLUMN, FORM(R_STRIKE), true);
    add_cell(noiseRow, kHakenColSL, FORM(R_NOISE), true);
    add_cell(noiseRow, kHakenColSR, FORM(R_NOISE), true);
    add_cell(kHakenRowBankA, kHakenColSL, FORM(R_BODY), true);
    add_cell(kHakenRowBankA, kHakenColSR, FORM(R_BODY), true);
}

static void ensure_laid_out(void) {
    if (!gLaidOut) {
        lay_out();
    }
}

static void paced_cell(tHakenMessage * m, uint8_t row, uint8_t column, uint8_t value, double pauseMs) {
    haken_matrix_cell(m, row, column, value);
    haken_midi_send(m);
    haken_message_clear(m);
    haken_midi_pause(pauseMs);
}

static void play_mode(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {MAT_POKE_POLY,       kPolyphonyIds[tp_step(panel_value(kDrumPolyphony), COUNT(kPolyphonyIds) - 1)]},
        {MAT_POKE_EXPANDABLE,                                                0},
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

static bool gPeaksLeft;   // the sound read back has them at something else

static uint32_t neutral_peaks(tHakenPoke * pokes) {
    uint32_t n = 0;

    for (uint8_t id = Q_PEAK_B1; id <= Q_PEAK_A3; id++) {
        pokes[n++] = (tHakenPoke){
            id, Q_NEUTRAL_PEAK
        };
    }

    gPeaksLeft = false;
    return n;
}

static void mend_peaks(tHakenMessage * m) {   // notes §6
    tHakenPoke pokes[8];

    if (gPeaksLeft) {
        haken_pokes(m, STREAM_BIQSIN_POKE, pokes, neutral_peaks(pokes));
    }
}

// notes §6: every property at zero (R and the peaks at their middle) so the columns alone say what the bank does
static void bank_properties(tHakenMessage * m) {
    tHakenPoke pokes[24];
    uint32_t   n = 0;

    for (uint8_t id = Q_SF; id <= (Q_F1 + 2); id++) {
        pokes[n++] = (tHakenPoke){
            id, (uint8_t)((id == Q_R) ? Q_NEUTRAL_R : 0)
        };
    }

    n += neutral_peaks(&pokes[n]);

    for (uint32_t k = 0; k < COUNT(kColumnProps); k++) {
        pokes[n++] = (tHakenPoke){
            (uint8_t)(Q_SEL3 + k), kColumnProps[k]
        };
    }

    haken_pokes(m, STREAM_BIQSIN_POKE, pokes, n);
}

// notes §1: bank A a 16-mode BiqBank, bank 1 a low-pass on the noise, SGs 1 and 2 dual, the reverb off
static void structural_pokes(tHakenMessage * m) {
    tHakenPoke pokes[16];
    uint32_t   n = 0;

    pokes[n++] = (tHakenPoke){
        kHakenMatPokeBankA, BANK_BIQ
    };
    pokes[n++] = (tHakenPoke){
        MAT_POKE_BQ_EXT_A, MODES_16
    };
    pokes[n++] = (tHakenPoke){
        MAT_POKE_COL_MODE_A1, 0
    };
    pokes[n++] = (tHakenPoke){
        MAT_POKE_COL_MODE_A2, 0
    };
    pokes[n++] = (tHakenPoke){
        kHakenMatPokeBankParamA, DEFLATE_DEFAULT
    };
    pokes[n++] = (tHakenPoke){
        (uint8_t)HAKEN_MAT_POKE_OSCFIL_TYPE(1), kHakenFilLowPass
    };
    pokes[n++] = (tHakenPoke){
        (uint8_t)HAKEN_MAT_POKE_OSCFIL_OPT(1), 0
    };

    pokes[n++] = (tHakenPoke){
        (uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_STRIKE_SWEEP), SG_TYPE_DUAL
    };
    pokes[n++] = (tHakenPoke){
        (uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_NOISE), SG_TYPE_DUAL
    };

    pokes[n++] = (tHakenPoke){
        MAT_POKE_NO_RECIRC, 1
    };
    pokes[n++] = (tHakenPoke){
        MAT_POKE_PEDAL2, CC_MACRO_VI
    };
    haken_pokes(m, kHakenStreamMat, pokes, n);
    bank_properties(m);
    play_mode(m);
}

static bool structural_ok(const tHakenPreset * p) {
    if (  (p->matPoke[kHakenMatPokeBankA] != BANK_BIQ) || (p->matPoke[MAT_POKE_BQ_EXT_A] != MODES_16)
       || (p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(1)] != kHakenFilLowPass)) {
        return false;
    }

    if ((p->matPoke[HAKEN_MAT_POKE_SG_TYPE(SG_STRIKE_SWEEP)] != SG_TYPE_DUAL) || (p->matPoke[HAKEN_MAT_POKE_SG_TYPE(SG_NOISE)] != SG_TYPE_DUAL)) {
        return false;
    }

    if (p->biqSin.length < (Q_SEL3 + COUNT(kColumnProps))) {   // notes §6: the columns are the bank's properties
        return false;
    }

    for (uint32_t k = 0; k < COUNT(kColumnProps); k++) {
        if (p->biqSin.bytes[Q_SEL3 + k] != kColumnProps[k]) {
            return false;
        }
    }

    return true;
}

// ---------------------------------------------------------------- values

static void control_messages(tHakenMessage * m, uint32_t id, double v) {
    switch (id) {
        case kDrumTune:         haken_macro(m, MACRO_TUNE, pow(2.0, tune_semitones(v) / 12.0) / TUNE_SPAN);
            break;
        case kDrumSpread:       haken_macro(m, MACRO_SPREAD, spread_of(v) / 2.0);
            break;
        case kDrumInharm:       haken_macro(m, MACRO_INHARM, v);
            break;
        case kDrumDecay:        haken_macro(m, MACRO_DECAY, bandwidth_of(v) / 2.0);
            break;
        case kDrumTone:         haken_macro(m, MACRO_TONE, (1.0 - v) * TONE_SA_MAX / 3.0);
            break;
        case kDrumRing:         haken_macro(m, MACRO_RING, (1.0 - v) * RING_SB_MAX);
            break;
        case kDrumBodyLevel:    haken_macro(m, MACRO_BODY, v);
            break;
        case kDrumStrike:       haken_macro(m, MACRO_STRIKE, v);
            break;
        case kDrumStrikeLength: haken_macro(m, MACRO_STRIKE_RATE, (1.0 / strike_seconds(v)) / STRIKE_RATE_MAX_HZ);
            break;
        case kDrumStrikeTone:   haken_macro(m, MACRO_STRIKE_TONE, strike_tone_khz(v) / STRIKE_TONE_MAX_KHZ);
            break;
        case kDrumSweep:        haken_macro(m, MACRO_SWEEP, (pow(2.0, sweep_semitones(v) / 12.0) - 1.0) / SWEEP_MAX);
            break;
        case kDrumSweepTime:    haken_macro(m, MACRO_SWEEP_RATE, tp_rate_macro(v));
            break;
        case kDrumNoise:        haken_macro(m, MACRO_NOISE, v);
            break;
        case kDrumNoiseDecay:   haken_macro(m, MACRO_NOISE_RATE, tp_rate_macro(v));
            break;
        case kDrumTouchLevel:       tp_hold_poke(FORM(R_TOUCH), eTpHeldTouch, tp_touch_floor(v));
            break;
        case kDrumTouchSensitivity: tp_hold_poke(FORM(R_TOUCH), eTpHeldTouchEnd, tp_touch_end(v));
            break;
        case kDrumTouchCurve:       tp_hold_poke(FORM(R_TOUCH), eTpHeldTouchCurve, tp_touch_curve(v));
            break;
        case kDrumPolyphony:    play_mode(m);
            break;
        case kDrumPreGain:      haken_cc(m, kHakenCh1, CC_PRE, (uint8_t)tp_step(v, 127));
            break;
        case kDrumPostGain:     haken_cc(m, kHakenCh1, CC_POST, (uint8_t)tp_step(v, 127));
            break;
        case kDrumVolume:       haken_cc(m, kHakenCh1, CC_VOLUME, (uint8_t)tp_step(v, 127));
            break;
        default:                break;
    }
}

// the values the formulas do not carry
static bool value_control(uint32_t id) {
    return (id != kDrumTouchLevel) && (id != kDrumTouchSensitivity) && (id != kDrumTouchCurve) && (id != kDrumPolyphony);
}

static void value_messages(tHakenMessage * m) {
    for (uint32_t id = kDrumFirstControl; id < kDrumControlEnd; id++) {
        if (value_control(id)) {
            control_messages(m, id, panel_value(id));
        }
    }

    haken_macro(m, MACRO_LAYOUT, (double)DRUM_LAYOUT_WORD / 0x2000);
}

static void drum_send_values(void) {
    static tHakenMessage m;

    haken_message_clear(&m);
    value_messages(&m);
    haken_midi_send(&m);
}

// subtractive.c notes §25: the knobs' names, category and author, as factory presets write them
#define DRUM_MACRO_NAMES \
   "i=Decay_decay ii=Tone_tone iii=Sweep_sweep iv=Spread_spread g1=Noise_noise g2=Strike_strike\nC=PE\nA=Osmoser"

// fm.c notes §7: the formulas, the types, the plain cells paced, the values, then the routing cells last
static void drum_send_template(void) {
    static tHakenMessage m;

    lay_out();
    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatClear);
    haken_midi_send(&m);
    haken_message_clear(&m);

    send_formulas();
    structural_pokes(&m);
    haken_midi_send(&m);
    haken_message_clear(&m);
    haken_midi_pause(BANK_PAUSE_MS);   // notes §1: a bank type changes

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

    haken_text_stream(&m, kHakenStreamText, DRUM_MACRO_NAMES);
    haken_text_stream(&m, kHakenStreamName, DRUM_PRESET_NAME);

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

// subtractive.c notes §28
static void drum_send_missing(const tHakenPreset * p) {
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

static void drum_change_layout(const tHakenPreset * p) {   // one layout: nothing structural to switch
    drum_send_missing(p);
}

static void drum_changed(uint32_t id, double normalized) {
    tHakenMessage m;

    ensure_laid_out();
    haken_message_clear(&m);
    mend_peaks(&m);
    control_messages(&m, id, normalized);
    haken_midi_send(&m);
}

static bool drum_take_layout_change(void) {
    return false;
}

static void drum_tick(void) {
    tp_send_held();
}

// ---------------------------------------------------------------- text

static void time_text(double seconds, char * out, size_t size) {
    if (seconds < 0.01) {
        snprintf(out, size, "%.1f ms", seconds * 1000.0);
    } else if (seconds < 1.0) {
        snprintf(out, size, "%d ms", (int)lround(seconds * 1000.0));
    } else {
        snprintf(out, size, "%.2f s", seconds);
    }
}

static bool drum_text(uint32_t id, double v, char * out, size_t size) {
    switch (id) {
        case kDrumTune:
            snprintf(out, size, "%+d st", (int)lround(tune_semitones(v)));
            return true;

        case kDrumSweep:
            snprintf(out, size, "+%d st", (int)lround(sweep_semitones(v)));
            return true;

        case kDrumSpread:
            snprintf(out, size, "%.2fx", spread_of(v));
            return true;

        case kDrumDecay:
            time_text(decay_seconds(v), out, size);
            return true;

        case kDrumStrikeLength:
            time_text(strike_seconds(v), out, size);
            return true;

        case kDrumStrikeTone:
            snprintf(out, size, "%.1f kHz", strike_tone_khz(v));
            return true;

        case kDrumSweepTime:
        case kDrumNoiseDecay:
            time_text(tp_env_time_s(v), out, size);
            return true;

        case kDrumInharm:
        case kDrumTone:
        case kDrumRing:
        case kDrumBodyLevel:
        case kDrumStrike:
        case kDrumNoise:
        case kDrumTouchLevel:
            snprintf(out, size, "%d%%", (int)lround(v * 100.0));
            return true;

        case kDrumTouchSensitivity:
            snprintf(out, size, "full at %d%%", (int)lround(100.0 * tp_touch_end(v) / 12.0));
            return true;

        case kDrumPreGain:
        case kDrumPostGain:
        case kDrumVolume:
            snprintf(out, size, "%d", tp_step(v, 127));
            return true;

        default:
            return false;
    }
}

// ---------------------------------------------------------------- recognising and reading back

static const char * gMismatch = "";

static const char * drum_mismatch(void) {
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
        snprintf(text, sizeof(text), "%u matrix cells where the drum has %u", (unsigned)used, (unsigned)gCellCount);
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
        gMismatch = "the bank, filter or SG types, or the BiqBank's columns";
        return false;
    }
    return true;
}

static bool drum_matches_intended(const tHakenPreset * p) {
    lay_out();
    return layout_matches(p);
}

// notes §2: m48 says it is the drum; every cell must be there
static bool drum_matches(const tHakenPreset * p) {
    if (lround(p->macro[MACRO_LAYOUT] * 0x2000) != DRUM_LAYOUT_WORD) {
        gMismatch = "no drum layout description (m48)";
        return false;
    }
    lay_out();
    return layout_matches(p);
}

static double inverse_log(double value, double at0, double at1) {
    return (value > 0.0) ? tp_clamp01(log(value / at0) / log(at1 / at0)) : 0.0;
}

static void drum_read_back(const tHakenPreset * p) {
    double ratio = p->macro[MACRO_TUNE] * TUNE_SPAN;
    double sweep = (p->macro[MACRO_SWEEP] * SWEEP_MAX) + 1.0;
    double rate  = p->macro[MACRO_STRIKE_RATE] * STRIKE_RATE_MAX_HZ;

    gPeaksLeft = false;

    for (uint32_t id = Q_PEAK_B1; id <= Q_PEAK_A3; id++) {
        gPeaksLeft |= (id < p->biqSin.length) && (p->biqSin.bytes[id] != Q_NEUTRAL_PEAK);
    }

    if (ratio > 0.0) {
        panel_set_value(kDrumTune, tp_clamp01(0.5 + ((12.0 * log2(ratio)) / (2.0 * TUNE_SEMITONES))));
    }
    panel_set_value(kDrumSweep, tp_clamp01((12.0 * log2(sweep)) / SWEEP_SEMITONES));
    panel_set_value(kDrumSpread, tp_clamp01(((p->macro[MACRO_SPREAD] * 2.0) - SPREAD_MIN) / (SPREAD_MAX - SPREAD_MIN)));
    panel_set_value(kDrumInharm, tp_clamp01(p->macro[MACRO_INHARM]));
    panel_set_value(kDrumDecay, decay_from_bandwidth(p->macro[MACRO_DECAY] * 2.0));
    panel_set_value(kDrumTone, tp_clamp01(1.0 - (p->macro[MACRO_TONE] * 3.0 / TONE_SA_MAX)));
    panel_set_value(kDrumRing, tp_clamp01(1.0 - (p->macro[MACRO_RING] / RING_SB_MAX)));
    panel_set_value(kDrumBodyLevel, tp_clamp01(p->macro[MACRO_BODY]));
    panel_set_value(kDrumStrike, tp_clamp01(p->macro[MACRO_STRIKE]));

    if (rate > 0.0) {
        panel_set_value(kDrumStrikeLength, inverse_log(1.0 / rate, STRIKE_MIN_S, STRIKE_MAX_S));
    }
    panel_set_value(kDrumStrikeTone, inverse_log(p->macro[MACRO_STRIKE_TONE] * STRIKE_TONE_MAX_KHZ, STRIKE_TONE_MIN_KHZ, STRIKE_TONE_MAX_KHZ));
    panel_set_value(kDrumSweepTime, tp_time_from_rate_macro(p->macro[MACRO_SWEEP_RATE]));
    panel_set_value(kDrumNoise, tp_clamp01(p->macro[MACRO_NOISE]));
    panel_set_value(kDrumNoiseDecay, tp_time_from_rate_macro(p->macro[MACRO_NOISE_RATE]));

    if (p->matPoke[MAT_POKE_POLY] > 1) {
        int best = 0;

        for (uint32_t k = 0; k < COUNT(kPolyphonyIds); k++) {
            if (abs(kPolyphonyIds[k] - p->matPoke[MAT_POKE_POLY]) < abs(kPolyphonyIds[best] - p->matPoke[MAT_POKE_POLY])) {
                best = (int)k;
            }
        }

        tp_set_choice(kDrumPolyphony, best, COUNT(kPolyphonyIds) - 1);
    }
    panel_set_value(kDrumPreGain, p->ch1[CC_PRE] / 127.0);
    panel_set_value(kDrumPostGain, p->ch1[CC_POST] / 127.0);
}

static uint32_t drum_layout_formulas(uint8_t * out) {
    for (uint32_t r = 0; r < kRoleCount; r++) {
        out[r] = FORM(r);
    }

    return kRoleCount;
}

static uint32_t drum_formula_list(uint8_t * out) {
    out[0] = FORM(R_TOUCH);
    return 1;
}

static bool drum_formulas_complete(const tHakenPreset * p) {
    return p->formulaRead[FORM(R_TOUCH)];
}

static void drum_read_back_formulas(const tHakenPreset * p) {
    const uint8_t * gate = p->formula[FORM(R_TOUCH)];

    if (p->formulaRead[FORM(R_TOUCH)]) {
        panel_set_value(kDrumTouchLevel, tp_clamp01(1.0 - (gate[kIdVBegZ] / 100.0)));
        panel_set_value(kDrumTouchSensitivity, tp_clamp01((12.0 - gate[kIdHEndZ]) / 9.0));
        tp_set_choice(kDrumTouchCurve, tp_index_of(kTpTouchCurveIds, 3, gate[kIdTransZ]), 2);
    }
}

static double env_view_value(uint32_t id, void * user) {
    (void)user;
    return panel_value(id);
}

static double env_view_seconds(uint32_t id, double normalized, void * user) {
    (void)id;
    (void)user;
    return tp_env_time_s(normalized);
}

static int32_t env_view_steps(uint32_t id, void * user) {
    (void)id;
    (void)user;
    return 1000;
}

static const tEnvValues kDrumEnvValues = {env_view_value, env_view_seconds, NULL, env_view_steps, NULL};

const tTemplate         kDrumTemplate  = {
    .name             = "drum",
    .article          = "a",
    .firstControl     = kDrumFirstControl,
    .controlCount     = kDrumControlEnd - kDrumFirstControl,
    .sendTemplate     = drum_send_template,
    .sendMissing      = drum_send_missing,
    .changeLayout     = drum_change_layout,
    .sendValues       = drum_send_values,
    .matches          = drum_matches,
    .matchesIntended  = drum_matches_intended,
    .mismatch         = drum_mismatch,
    .readBack         = drum_read_back,
    .readBackFormulas = drum_read_back_formulas,
    .formulasComplete = drum_formulas_complete,
    .layoutFormulas   = drum_layout_formulas,
    .formulaList      = drum_formula_list,
    .takeLayoutChange = drum_take_layout_change,
    .tick             = drum_tick,
    .changed          = drum_changed,
    .text             = drum_text,
    .envelope         = &kDrumEnvValues,
};
