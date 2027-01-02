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

// Notes: Docs/code-notes/hakenEditor.c.md - "// notes §k" refers there.

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#define GL_SILENCE_DEPRECATION    1
#include <GLFW/glfw3.h>
#pragma clang diagnostic pop

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hakenEditor.h"
#include "hakenShared.h"
#include "hakenPages.h"
#include "hakenGraphs.h"
#include "hakenPresets.h"
#include "hakenMidi.h"
#include "hakenProtocol.h"
#include "transfer.h"
#include "osmoserHelp.h"
#include "tooltip.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "geometry.h"
#include "utilsGraphics.h"
#include "contextMenu.h"
#include "inputState.h"
#include "breakpointGraph.h"
#include "buttonPress.h"
#include "connections.h"
#include "matrixWords.h"


#define TEXT_H            (10.0)
#define SMALL_H           (8.0)
#define LIST_W            (58.0)     // the formula list, right of the matrix or the formula
#define LIST_ROW_H        (12.0)
#define ROW_LABEL_W       (62.0)
#define HEAD_H            (30.0)     // the column headings: type, then the column names
#define CELL_H            (13.0)
#define GROUP_GAP         (4.0)
#define READ_TIMEOUT_S    (0.6)      // notes §3: a formula request with no answer
#define READ_AHEAD        (2)        // notes §3: formula requests out at once
#define READ_BACK_S       (0.3)      // notes §6: a formula is read again this long after an edit
#define DOUBLE_CLICK_S    (0.4)
#define UNDO_STEPS        (64)
#define BUTTONS_MAX       (12)
#define BUTTON_H          (12.0)
#define DRAG_STEP_PX      (4.0)      // a number field moves one step per this many pixels
#define DECIMAL_DIGITS    (4)

static const tRgb        kColourGrid     = {0.24, 0.24, 0.26};
static const tRgb        kColourGridAlt  = {0.27, 0.27, 0.29};
static const tRgb        kColourCross    = {0.33, 0.31, 0.27};
static const tRgb        kColourAgain    = {0.42, 0.24, 0.21};
static const tRgb        kColourSelected = {0.95, 0.35, 0.25};
static const tRgb        kColourText     = {0.92, 0.92, 0.94};
static const tRgb        kColourDim      = {0.55, 0.55, 0.58};
static const tRgb        kColourHeading  = {0.80, 0.75, 0.45};
static const tRgb        kColourFormula  = {0.95, 0.55, 0.45};
static const tRgb        kColourConstant = {0.55, 0.75, 0.95};
static const tRgb        kColourChip     = {0.20, 0.20, 0.22};

// ---------------------------------------------------------------------------------------------------------------
// Names, from HakenMidi.h's value lists

static const char *const kOscFilType[]   = {
    "DSF",     "Int DSF", "Jenny",     "Phase",     "Noise",    "LP",   "HP",       "BP",    "Notch", "AllPass",
    "LoShelf", "HiShelf", "LP 1-pole", "HP 1-pole", "Multiply", "Tanh", "BitCrush", "Grain", "PWM",   "Ladder",
};
static const char *const kOscFilShort[]  = {
    "DSF", "iDSF", "Jny", "Phs", "Nse", "LP", "HP", "BP", "BR", "AP", "LS", "HS", "LP1", "HP1", "Mul", "Tnh", "Crs", "Grn", "PWM", "Lad",
};
#define OSCFIL_TYPES    (sizeof(kOscFilType) / sizeof(kOscFilType[0]))

static const char *const kBankType[]     = {
    "BiqBank", "BiqGraph", "BiqMouth", "SineBank", "SineSpray", "WaveBank", "HarMan", "ModMan", "CVC", "Kinetic", "Additive",
};
static const char *const kBankCType[]    = {
    "VoiceDelay", "SummedDelay", "MicroDelay", "FormulaDelay", "SineSpray", "WaveBank", "HarMan", "", "CVC",
};
static const uint8_t     kBankAValues[]  = {0, 1, 2, 3, 4, 5, 6, 7, 9, 10};
static const uint8_t     kBankBValues[]  = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
static const uint8_t     kBankCValues[]  = {0, 1, 2, 3, 4, 5, 6, 8};

static const char *const kSgType[]       = {"Continuous", "Single cycle", "Phase input", "Dual"};
static const char *const kSgShort[]      = {"cont", "1-shot", "phase", "dual"};

static const char *const kRowTyp1[]      = {"Audio L/R", "Tap 1/2", "Mono audio, taps 1+2"};
static const char *const kRowTyp2[]      = {"Submix L/R", "Tap 3/4", "Mono submix, taps 3+4", "Audio L/R", "Mono audio, taps 3+4"};
static const char *const kRow1Label[][2] = {{"Aud L", "Aud R"}, {"Tap 1", "Tap 2"}, {"Aud M", "Tap 12"}};
static const char *const kRow2Label[][2] = {{"Sub L", "Sub R"}, {"Tap 3", "Tap 4"}, {"Sub M", "Tap 34"}, {"Aud L", "Aud R"}, {"Aud M", "Tap 34"}};


static const char *const kCascade[]      = {"1 stage", "2 stages", "3 stages", "4 stages"};
static const char *const kPwmOpt[]       = {"Linear", "Exponential"};
static const char *const kPhaseOpt[]     = {"Sum of 7", "Ramp up", "Ramp down", "Triangle"};
static const char *const kJennyOpt[]     = {"Sharp decay", "Smooth decay", "Hann decay", "No decay"};
static const char *const kLadderOpt[]    = {"Transistor", "Diode"};

static const char *const kReciDial[]     = {"Dial 1", "Dial 2", "Dial 3", "Dial 4", "Dial 5", "Dial 6", "Mix"};
static const char *const kOp[]           = {"W + X + Y + Z", "W * (X + Y + Z)", "(W + X + Y) * Z", "(W + X) * (Y + Z)", "W * X + Y * Z"};
static const char *const kMult[]         = {"x 0.001", "x 0.01", "x 0.1", "x 1", "x 10", "x 100", "x 1000", "x 1 (7)"};
static const char *const kScaleW[]       = {"None", "Macro", "Macro x127", "1 / fingers", "Voice number", "If voice 1", "1 / poly"};
static const char *const kInitX[]        = {"Continuous", "Initial", "Derivative", "Relative", "Cont. no trim", "Initial no trim", "Deriv. no trim", "Rel. no trim"};
static const char *const kInitY[]        = {"Continuous", "Initial", "Derivative", "Relative"};
static const char *const kInitZ[]        = {"Continuous", "Initial", "Derivative", "Release F", "Release P"};
static const char *const kTransX[]       = {"Octaves", "kHz", "Linear", "Gentle S", "Squared", "Square root", "Two step", "Three step", "Graph", "Offset 1", "Offset 2", "Steep S"};
static const char *const kTransYZ[]      = {"Linear", "Gentle S", "Squared", "Square root", "Two step", "Three step", "Graph", "Offset 1", "Offset 2", "Steep S"};
static const char *const kQuant[]        = {"Off", "1", "2", "3", "4", "5", "7", "12", "24", "36", "48", "96"};
static const char *const kAncOp[]        = {"Multiply", "Abs, multiply", "Invert, multiply", "Divide", "Add", "Subtract", "Power", "Log", "Modulo", "Quantize", "Min", "Max", "Crossing"};
static const char *const kAncDom[]       = {"WXYZ", "W", "X", "Y", "Z"};
static const char *const kAncLookup[]    = {"None", "Graph", "Offset 1", "Offset 2", "Graph 48", "Offset 1, 48", "Offset 2, 48"};
static const char *const kOnOff[]        = {"Off", "On"};
static const char *const kTaps[]         = {"Tap 1", "Tap 2", "Tap 3", "Tap 4"};
static const char *const kBlend[]        = {"Off", "Secondary", "Formula", "Macro", "Ch 1 note", "Duplex", "Sustain", "Sostenuto", "Sostenuto 2"};

// Lists built at start, too long to write out (notes §5)
#define NAME_LEN    (16)
static char              gSgWName[14][NAME_LEN];
static char              gShapeName[57][NAME_LEN];
static char              gSgMName[48][NAME_LEN];
static char              gMacroName[96][NAME_LEN];    // idSWMacr and BlMacForm: 0 is i
static char              gMacroOrNone[91][NAME_LEN];  // idXMacr/YMacr/ZMacr: 0 none, 1 is i
static char              gAncValName[127][NAME_LEN];
static char              gFormulaOrNone[45][NAME_LEN];
static const char *      gSgWNames[14];
static const char *      gShapeNames[57];
static const char *      gSgMNames[48];
static const char *      gMacroNames[96];
static const char *      gMacroOrNoneNames[91];
static const char *      gAncValNames[127];
static const char *      gFormulaOrNoneNames[45];

static void formula_name(uint32_t f, char * out, size_t size) {
    if ((f >= 1) && (f <= 22)) {
        snprintf(out, size, "%c", (char)('A' + f - 1));
    } else if ((f >= 23) && (f <= 44)) {
        snprintf(out, size, "%c'", (char)('A' + f - 23));
    } else {
        snprintf(out, size, "-");
    }
}

static void macro_name(uint32_t macro, char * out, size_t size) {   // 1..6 i..vi, 7..90 m7..m90
    static const char *const kRoman[] = {"i", "ii", "iii", "iv", "v", "vi"};

    if ((macro >= 1) && (macro <= 6)) {
        snprintf(out, size, "%s", kRoman[macro - 1]);
    } else {
        snprintf(out, size, "m%u", macro);
    }
}

static void build_names(void) {
    static const char *const kShapes[]   = {
        "Ramp up", "Ramp down", "Pulse", "Pulse at end", "Triangle", "Hann", "Gentle up", "Steep up", "Gentle down", "Steep down", "Square", "Sine",
    };
    static const char *const kAncConst[] = {"0", "0.25", "0.5", "1", "1.5", "2", "3", "4", "5", "10"};
    char                     f[8];

    snprintf(gSgWName[0], NAME_LEN, "Constant");
    snprintf(gSgWName[1], NAME_LEN, "Gated");

    for (int i = 0; i < 5; i++) {
        snprintf(gSgWName[2 + i], NAME_LEN, "SG %d", i + 1);
        snprintf(gSgWName[7 + i], NAME_LEN, "SG %db", i + 1);
    }

    snprintf(gSgWName[12], NAME_LEN, "Delay tap");
    snprintf(gSgWName[13], NAME_LEN, "RMS of row");

    for (int i = 0; i < 57; i++) {
        if (i < 12) {
            snprintf(gShapeName[i], NAME_LEN, "%s", kShapes[i]);
        } else if (i == 12) {
            snprintf(gShapeName[i], NAME_LEN, "S&H row");
        } else {
            formula_name((uint32_t)(i - 12), f, sizeof(f));
            snprintf(gShapeName[i], NAME_LEN, "S&H %s", f);
        }
    }

    for (int i = 0; i < 48; i++) {
        if (i < 4) {
            snprintf(gSgMName[i], NAME_LEN, "%s", (const char *[]){"None", "90 deg", "180 deg", "270 deg"}
                     [i]);
        } else {
            formula_name((uint32_t)(i - 3), f, sizeof(f));
            snprintf(gSgMName[i], NAME_LEN, "Phase %s", f);
        }
    }

    for (int i = 0; i < 96; i++) {
        if (i < 90) {
            macro_name((uint32_t)(i + 1), gMacroName[i], NAME_LEN);
        } else {
            snprintf(gMacroName[i], NAME_LEN, "(%d)", i);
        }
    }

    snprintf(gMacroOrNone[0], NAME_LEN, "None");

    for (int i = 1; i < 91; i++) {
        macro_name((uint32_t)i, gMacroOrNone[i], NAME_LEN);
    }

    for (int i = 0; i < 127; i++) {
        if (i < 10) {
            snprintf(gAncValName[i], NAME_LEN, "%s", kAncConst[i]);
        } else if (i < 54) {
            formula_name((uint32_t)(i - 9), gAncValName[i], NAME_LEN);
        } else if (i < 60) {
            macro_name((uint32_t)(i - 53), gAncValName[i], NAME_LEN);
        } else if (i < 126) {
            macro_name((uint32_t)(i - 53), gAncValName[i], NAME_LEN);
        } else {
            snprintf(gAncValName[i], NAME_LEN, "MIDI clock");
        }
    }

    snprintf(gFormulaOrNone[0], NAME_LEN, "None");

    for (int i = 1; i < 45; i++) {
        formula_name((uint32_t)i, gFormulaOrNone[i], NAME_LEN);
    }

    for (int i = 0; i < 14; i++) {
        gSgWNames[i] = gSgWName[i];
    }

    for (int i = 0; i < 57; i++) {
        gShapeNames[i] = gShapeName[i];
    }

    for (int i = 0; i < 48; i++) {
        gSgMNames[i] = gSgMName[i];
    }

    for (int i = 0; i < 96; i++) {
        gMacroNames[i] = gMacroName[i];
    }

    for (int i = 0; i < 91; i++) {
        gMacroOrNoneNames[i] = gMacroOrNone[i];
    }

    for (int i = 0; i < 127; i++) {
        gAncValNames[i] = gAncValName[i];
    }

    for (int i = 0; i < 45; i++) {
        gFormulaOrNoneNames[i] = gFormulaOrNone[i];
    }
}

// ---------------------------------------------------------------------------------------------------------------
// What the instrument holds, with our own edits laid over it until the next reply (notes §2)

static tHakenPreset gView;
static uint32_t     gViewSerial;
static uint32_t     gViewFormulaSerial;
static bool         gHaveView;
static int          gSelRow   = -1;
static int          gSelCol   = -1;
static int          gHoverRow = -1;
static int          gHoverCol = -1;
static uint32_t     gFormula  = 1;        // the formula the FORMULAS page shows, 1..44
static bool         gSecondary;           // notes §7: the formula's secondary values are being edited
static double       gEditedAt[HAKEN_FORMULAS];
static bool         gReadBackDue[HAKEN_FORMULAS];
static char         gDecimal[DECIMAL_DIGITS + 1]; // notes §4: digits typed after a '.'
static bool         gDecimalEntry;
static int          gPrimeRow = -1;               // notes §4: a letter just typed here takes a following '
static int          gPrimeCol = -1;

static double now_s(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}

static bool on_screen(void) {
    return panel_mode() == HAKEN_EDITOR_MODE;
}

static uint8_t cell_value(int r, int c) {
    return gView.matrix[r][c] & (uint8_t) ~kHakenMatMuted;
}

static bool cell_muted(int r, int c) {
    return (gView.matrix[r][c] & kHakenMatMuted) != 0;
}

// ---- The same sound for matrixWords.c and the CONNECTIONS page (notes §11)

static tMatrixSound gWords;

const char * he_macro_key(uint32_t macro) {   // notes §14: a preset names v and vi either way
    static const char *const kKeys[]  = {"i=", "ii=", "iii=", "iv=", "g1=", "g2="};
    static const char *const kRoman[] = {"v=", "vi="};
    char                     value[64];

    if ((macro >= 5) && haken_text_field(gView.conText, kRoman[macro - 5], value, sizeof(value))) {
        return kRoman[macro - 5];
    }
    return kKeys[macro - 1];
}

void he_macro_label(uint32_t macro, char * out, size_t size) {   // from the preset's own text: "i=bright_x ii=..."
    char         value[96];
    const char * at = value;

    haken_text_field(gView.conText, he_macro_key(macro), value, sizeof(value));

    if (strchr(value, '_') != NULL) {            // the display's short name, then the whole one
        at = strchr(value, '_') + 1;
    }
    snprintf(out, size, "%s", at);

    for (char * c = out; *c != '\0'; c++) {
        *c = (*c == '_') ? ' ' : *c;
    }
}

int he_get(tHakenStore store, uint8_t id);

static const tMatrixSound * in_words(void) {
    static char labels[6][16];

    memcpy(gWords.cell, gView.matrix, sizeof(gWords.cell));
    memcpy(gWords.digits, gView.matDec, sizeof(gWords.digits));
    memcpy(gWords.setting, gView.matPoke, sizeof(gWords.setting));
    memcpy(gWords.formula, gView.formula, sizeof(gWords.formula));
    memcpy(gWords.known, gView.formulaRead, sizeof(gWords.known));
    memset(gWords.selected, 0, sizeof(gWords.selected));

    for (uint32_t i = 0; i < 6; i++) {
        gWords.selected[0][i] = ((18 + i) < gView.biqSin.length) ? gView.biqSin.bytes[18 + i] : 0;
        gWords.selected[1][i] = ((42 + i) < gView.biqSin.length) ? gView.biqSin.bytes[42 + i] : 0;
        he_macro_label(i + 1, labels[i], sizeof(labels[i]));
        gWords.macro[i + 1]   = labels[i];
    }

    for (uint32_t i = 0; i < 4; i++) {
        gWords.kinetic[0][i] = (uint8_t)he_get(eStoreKinetic, (uint8_t)(13 + i));
        gWords.kinetic[1][i] = (uint8_t)he_get(eStoreKinetic, (uint8_t)(37 + i));
    }

    return &gWords;
}

static bool formula_in_matrix(uint32_t f) {
    for (int r = 0; r < HAKEN_ROWS; r++) {
        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            if (cell_value(r, c) == f) {
                return true;
            }
        }
    }

    return false;
}

// ---------------------------------------------------------------------------------------------------------------
// Reading formulas, one at a time (notes §3)

static uint8_t  gQueue[HAKEN_FORMULAS];
static uint32_t gQueueCount;
static uint32_t gQueueNext;
static uint8_t  gAsking[HAKEN_FORMULAS];
static double   gAskedAt[HAKEN_FORMULAS];
static uint32_t gAskingCount;
static uint32_t gQueuedSerial;
static double   gQueueStart;
static bool     gQueueLogged;
static uint32_t gQueuedFormulas;

static void queue_formulas(void) {
    gQueueCount   = 0;
    gQueueNext    = 0;
    gAskingCount  = 0;
    gQueueStart   = now_s();
    gQueueLogged  = false;

    for (uint32_t f = 1; f < HAKEN_FORMULAS; f++) {
        if (formula_in_matrix(f) || (f == gFormula)) {   // notes §3: the rest are read when chosen
            gQueue[gQueueCount++] = (uint8_t)f;
        }
    }

    gQueuedSerial = gViewSerial;
}

static void queue_more(void) {   // the formulas that those read so far use
    bool taken[HAKEN_FORMULAS];

    mw_taken(in_words(), taken);

    for (uint32_t f = 1; f < HAKEN_FORMULAS; f++) {
        if (taken[f] && !gView.formulaRead[f] && (memchr(gQueue, (int)f, gQueueCount) == NULL)) {
            gQueue[gQueueCount++] = (uint8_t)f;
        }
    }
}

static uint32_t read_ahead(void) {
    const char * env = getenv("OSMOSER_READ_AHEAD");
    int          n   = (env != NULL) ? atoi(env) : READ_AHEAD;

    return (n < 1) ? 1 : ((n > HAKEN_FORMULAS) ? HAKEN_FORMULAS : (uint32_t)n);
}

static double read_timeout(void) {   // OSMOSER_READ_TIMEOUT: a test aid
    const char * env = getenv("OSMOSER_READ_TIMEOUT");

    return (env != NULL) ? atof(env) : READ_TIMEOUT_S;
}

// notes §3: up to read_ahead() requests out at once; one that times out is given up, not repeated
static void ask_formulas(void) {
    double   now  = now_s();
    uint32_t kept = 0;

    if (transfer_running() || panel_dragging()) {
        return;
    }

    for (uint32_t i = 0; i < gAskingCount; i++) {
        if (!gView.formulaRead[gAsking[i]] && ((now - gAskedAt[i]) < read_timeout())) {
            gAsking[kept]  = gAsking[i];
            gAskedAt[kept] = gAskedAt[i];
            kept++;
        }
    }

    gAskingCount = kept;

    while ((gQueueNext < gQueueCount) && (gAskingCount < read_ahead())) {
        uint8_t f = gQueue[gQueueNext++];

        if (!gView.formulaRead[f]) {
            haken_midi_request_formula(f);
            gAsking[gAskingCount]  = f;
            gAskedAt[gAskingCount] = now;
            gAskingCount++;
        }
    }

    if (!gQueueLogged && (gQueueNext >= gQueueCount) && (gAskingCount == 0) && (getenv("OSMOSER_TIMING") != NULL)) {
        uint32_t read = 0, sum = 0;

        for (uint32_t i = 0; i < gQueueCount; i++) {
            read += gView.formulaRead[gQueue[i]] ? 1 : 0;

            for (uint32_t id = 0; id < 128; id++) {
                sum = (sum * 31u) + gView.formula[gQueue[i]][id];
            }
        }

        fprintf(stderr, "Osmoser: %u of %u formulas read in %.2f s, %u ahead (check %08x)\n", read, gQueueCount, now - gQueueStart, read_ahead(), sum);

        for (uint32_t i = 0; i < gQueueCount; i++) {   // notes §3: how far each is from a fresh formula
            char name[8];

            formula_name(gQueue[i], name, sizeof(name));
            fprintf(stderr, "  %s%s %u", name, formula_in_matrix(gQueue[i]) ? "*" : "", haken_formula_differences(gView.formula[gQueue[i]]));
        }

        fprintf(stderr, "\n");
        gQueueLogged = true;
    }
}

static void undo_forget(void);
static void follow_live(const tHakenPreset * p, bool whole);
static bool same_sound_text(const char * a, const char * b);

static bool gDragKept;       // notes §12: this drag has its undo step

static void follow_instrument(void) {
    static tHakenPreset p;
    double              now = now_s();

    haken_midi_preset(&p);

    if (p.serial != gViewSerial) {
        if (!same_sound_text(p.conText, gView.conText)) {   // another preset (notes §12)
            undo_forget();
        }
        gView              = p;
        gViewSerial        = p.serial;
        gViewFormulaSerial = p.formulaSerial;
        gHaveView          = (p.serial > 0);
        follow_live(&p, true);
        synthlib_request_redraw();
    } else if (p.formulaSerial != gViewFormulaSerial) {
        gViewFormulaSerial = p.formulaSerial;

        for (uint32_t f = 1; f < HAKEN_FORMULAS; f++) {
            bool editing = gReadBackDue[f] || ((f == gFormula) && panel_dragging());   // notes §6

            if (p.formulaRead[f] && !editing) {
                memcpy(gView.formula[f], p.formula[f], sizeof(gView.formula[f]));
                gView.formulaRead[f] = true;
            }
        }

        synthlib_request_redraw();
    }

    if (!panel_dragging()) {
        follow_live(&p, false);
    }

    for (uint32_t f = 1; f < HAKEN_FORMULAS; f++) {   // notes §6
        if (gReadBackDue[f] && !panel_dragging() && ((now - gEditedAt[f]) >= READ_BACK_S)) {
            gReadBackDue[f] = false;
            haken_midi_request_formula((uint8_t)f);
        }
    }
}

static void set_cell(int r, int c, uint8_t value, uint16_t digits);
static void toggle_mute(int r, int c);
static void poke_formula(uint8_t id, uint8_t value, int negId, bool negative);

// notes §10: OSMOSER_HAKEN_TEST=1 - a decimal, a mute and a clear in one empty cell, then formula A's height
// nudged and put back, each read back from the instrument
static void self_test(void) {
    static int      step = -1;
    static double   at;
    static int      row = 0, col = 60;
    static uint8_t  height;
    static uint32_t serial;
    double          now  = now_s();
    bool            ok;

    if ((step == -1) && gHaveView && gView.formulaRead[1]) {
        if (cell_value(row, col) != 0) {
            fprintf(stderr, "haken test: cell %d,%d is in use - not testing\n", row, col);
            step = 99;
            return;
        }
        height = gView.formula[1][42];
        step   = 0;
    }

    if ((step < 0) || (step >= 99) || ((now - at) < 1.0)) {
        return;
    }

    switch (step) {
        case 0: case 2: case 4:     // write, then ask for the configuration

            if (step == 0) {
                set_cell(row, col, kHakenMatDec, 1234);
            } else if (step == 2) {
                toggle_mute(row, col);
            } else {
                set_cell(row, col, 0, 0);
            }
            serial   = gViewSerial;
            haken_midi_request_config();
            break;

        case 1: case 3: case 5:

            if (gViewSerial == serial) {
                return;             // no reply yet
            }
            ok       = (step == 1) ? ((gView.matrix[row][col] == kHakenMatDec) && (gView.matDec[row][col] == 1234))
               : (step == 3) ? (gView.matrix[row][col] == (kHakenMatDec | kHakenMatMuted)) : (gView.matrix[row][col] == 0);
            fprintf(stderr, "haken test: %s %s (cell %u, digits %u)\n", (step == 1) ? "decimal .1234" : ((step == 3) ? "mute" : "clear"),
                    ok ? "OK" : "FAILED", gView.matrix[row][col], gView.matDec[row][col]);
            break;

        case 6:
            gFormula = 1;
            poke_formula(42, (uint8_t)((height < 100) ? (height + 1) : (height - 1)), 13, false);
            break;

        case 7:

            if (gReadBackDue[1] || !gView.formulaRead[1]) {
                return;
            }
            ok       = gView.formula[1][42] == ((height < 100) ? (height + 1) : (height - 1));
            fprintf(stderr, "haken test: formula A height %u -> %u %s\n", height, gView.formula[1][42], ok ? "OK" : "FAILED");
            poke_formula(42, height, 13, false);
            break;

        case 8:

            if (gReadBackDue[1]) {
                return;
            }
            fprintf(stderr, "haken test: formula A height back to %u %s\n", gView.formula[1][42], (gView.formula[1][42] == height) ? "OK" : "FAILED");
            step     = 99;
            return;
    }
    at = now;
    step++;
}

static void watch_tick(void);

void haken_editor_tick(void) {
    gDragKept = gDragKept && panel_dragging();
    follow_instrument();
    haken_pages_tick();
    haken_presets_tick();
    watch_tick();

    if (getenv("OSMOSER_HAKEN_TEST") != NULL) {
        self_test();
    }

    if (!on_screen() || !gHaveView) {
        return;
    }

    if (gQueuedSerial != gViewSerial) {
        queue_formulas();
    }

    if ((gQueueNext == gQueueCount) && (gViewFormulaSerial != gQueuedFormulas)) {
        gQueuedFormulas = gViewFormulaSerial;
        queue_more();
    }
    ask_formulas();
}

// ---------------------------------------------------------------------------------------------------------------
// Sending edits

static void send(const tHakenMessage * m) {
    if (!haken_midi_send(m)) {
        return;
    }
    synthlib_request_redraw();
}

// ---- Undo: what the matrix, its settings and the formulas were before each edit (notes §12)

typedef tHakenSound tBefore;

static tBefore  gUndo[UNDO_STEPS];
static uint32_t gUndoCount;      // steps that can be undone; what is above them, up to gUndoTop, can be redone
static uint32_t gUndoTop;
static int      gTogether;       // edits that are one step

static void undo_forget(void) {
    gUndoCount = 0;
    gUndoTop   = 0;
}

static void keep_view(tBefore * b) {
    memcpy(b->matrix, gView.matrix, sizeof(b->matrix));
    memcpy(b->matDec, gView.matDec, sizeof(b->matDec));
    memcpy(b->formula, gView.formula, sizeof(b->formula));
    memcpy(b->formulaRead, gView.formulaRead, sizeof(b->formulaRead));
    memcpy(b->macro, gView.macro, sizeof(b->macro));
    memcpy(b->conText, gView.conText, sizeof(b->conText));
    memcpy(b->name, gView.name, sizeof(b->name));

    for (int st = 0; st < eStores; st++) {
        for (uint8_t id = 0; id < he_store_size((tHakenStore)st); id++) {
            b->stored[st][id] = (uint8_t)he_get((tHakenStore)st, id);
        }
    }
}

static void before_edit(void) {
    if ((gTogether > 0) || (gDragKept && panel_dragging())) {
        return;
    }
    gDragKept = panel_dragging();

    if (gUndoCount == UNDO_STEPS) {
        memmove(&gUndo[0], &gUndo[1], sizeof(gUndo) - sizeof(gUndo[0]));
        gUndoCount--;
    }
    keep_view(&gUndo[gUndoCount]);
    gUndoTop  = ++gUndoCount;
}

static void one_step_begin(void) {
    before_edit();
    gTogether++;
}

static void one_step_end(void) {
    gTogether--;
}

// ---- Every setting that is a number with an id, whichever way it is sent (notes §14)

uint8_t he_store_size(tHakenStore store) {
    static const uint8_t kSize[eStores] = {
        [eStoreCh1]   = 127, [eStoreGrid]    =  1, [eStoreMacro]   =  7, [eStoreMat] = 126, [eStoreConv] = 29, [eStoreKinetic] = 48, [eStoreBiqSin] = 48,
        [eStoreGraph] = 48,  [eStoreGraphO1] = 48, [eStoreGraphO2] = 48,
    };

    return kSize[store];
}

static tHakenBytes * bytes_of(tHakenStore store) {
    switch (store) {
        case eStoreConv:
            return &gView.conv;

        case eStoreKinetic:
            return &gView.kinetic;

        case eStoreBiqSin:
            return &gView.biqSin;

        case eStoreGraph:
        case eStoreGraphO1:
        case eStoreGraphO2:
            return &gView.graph[store - eStoreGraph];

        default:
            return NULL;
    }
}

static uint8_t stream_of(tHakenStore store) {
    switch (store) {
        case eStoreConv:
            return kHakenStreamConvPoke;

        case eStoreKinetic:
            return kHakenStreamKineticPoke;

        case eStoreBiqSin:
            return kHakenStreamBiqSinPoke;

        case eStoreMat:
            return kHakenStreamMat;

        default:
            return (uint8_t)(kHakenStreamGraphPoke + (store - eStoreGraph));
    }
}

// what the instrument starts from, where its reply leaves a stream out for being unused
static uint8_t unsaid(tHakenStore store, uint8_t id) {
    static const uint8_t kBiqSin[24] = {0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0, 50, 50, 50, 50, 50, 50, 1, 3, 6, 5, 8, 0};

    switch (store) {
        case eStoreConv:
            return (uint8_t)(((id >= 8) && (id < 12)) ? 127 : (((id >= 12) && (id < 20)) ? 64 : ((id >= 20) && (id < 28)) ? 127 : 0));

        case eStoreBiqSin:
            return kBiqSin[id % 24];

        case eStoreGraph:
            return 96;

        case eStoreGraphO1:
        case eStoreGraphO2:
            return 48;

        default:
            return 0;
    }
}

int he_get(tHakenStore store, uint8_t id) {
    const tHakenBytes * b = bytes_of(store);

    if (id >= he_store_size(store)) {
        return 0;
    }

    if (b != NULL) {
        return (id < b->length) ? b->bytes[id] : unsaid(store, id);
    }

    switch (store) {
        case eStoreCh1:
            return gView.ch1[id];

        case eStoreGrid:
            return gView.grid;

        case eStoreMacro:
            return (int)lround(gView.macro[id] * 127.0);

        default:
            return gView.matPoke[id];
    }
}

static void put_in_view(tHakenStore store, uint8_t id, uint8_t value) {
    tHakenBytes * b = bytes_of(store);

    if (b != NULL) {
        while (b->length < he_store_size(store)) {
            b->bytes[b->length] = unsaid(store, (uint8_t)b->length);
            b->length++;
        }
        b->bytes[id] = value;
    } else if (store == eStoreCh1) {
        gView.ch1[id] = value;
    } else if (store == eStoreGrid) {
        gView.grid = value;
    } else if (store == eStoreMacro) {
        gView.macro[id] = value / 127.0;
    } else {
        gView.matPoke[id] = value;
    }
}

void he_set_many(tHakenStore store, const tHakenPoke * pokes, uint32_t count) {   // one message, one undo step
    tHakenMessage m;
    uint32_t      changed = 0;

    for (uint32_t i = 0; i < count; i++) {
        changed += ((pokes[i].id < he_store_size(store)) && (he_get(store, pokes[i].id) != pokes[i].value)) ? 1 : 0;
    }

    if (changed == 0) {
        return;
    }
    before_edit();
    haken_message_clear(&m);

    if (store >= eStoreMat) {
        haken_cc(&m, kHakenCh16, kHakenCcStream, stream_of(store));
    }

    for (uint32_t i = 0; i < count; i++) {
        uint8_t id = pokes[i].id, value = pokes[i].value;

        if ((id >= he_store_size(store)) || (he_get(store, id) == value)) {
            continue;
        }

        if (store == eStoreCh1) {
            haken_cc(&m, kHakenCh1, id, value);
        } else if (store == eStoreGrid) {
            haken_cc(&m, kHakenCh16, kHakenCcGrid, value);
        } else if (store == eStoreMacro) {
            haken_macro(&m, id, value / 127.0);
        } else {
            haken_stream_pair(&m, id, value);
        }
        put_in_view(store, id, value);
    }

    send(&m);
    synthlib_request_redraw();
}

void he_set(tHakenStore store, uint8_t id, uint8_t value) {
    he_set_many(store, &(tHakenPoke){id, value}, 1);
}

static void set_mat_poke(uint8_t id, uint8_t value) {
    he_set(eStoreMat, id, value);
}

// notes §14: a preset's name and its text, as a stream each
void he_set_text(bool name, const char * text) {
    tHakenMessage m;
    char *        into = name ? gView.name : gView.conText;
    size_t        size = name ? 33 : 257;   // as many as the instrument takes

    if (strncmp(into, text, size - 1) == 0) {
        return;
    }
    before_edit();
    snprintf(into, size, "%s", text);
    haken_message_clear(&m);
    haken_text_stream(&m, name ? kHakenStreamName : kHakenStreamText, into);
    send(&m);
    synthlib_request_redraw();
}

static bool same_sound_text(const char * a, const char * b) {   // but for what ends it
    size_t na = strlen(a), nb = strlen(b);

    while ((na > 0) && ((unsigned char)a[na - 1] <= ' ')) {
        na--;
    }

    while ((nb > 0) && ((unsigned char)b[nb - 1] <= ' ')) {
        nb--;
    }
    return (na == nb) && (memcmp(a, b, na) == 0);
}

// a channel 1 control that is a macro, its low bits, or a pedal: not a setting of its own, or not one to undo
bool he_ch1_is_setting(uint8_t cc) {
    return ((cc >= 8) && (cc <= 10)) || ((cc >= 18) && (cc <= 28)) || (cc == 65) || ((cc >= 76) && (cc <= 79)) || ((cc >= 83) && (cc <= 96) && (cc != 86));
}

// notes §15: knobs turned on the instrument, and streams that came by themselves. Only what changed since last seen, so
// an edit of ours stays; and in the undo steps too, which are not to turn the knob back
static void follow_live(const tHakenPreset * p, bool whole) {
    static tHakenPreset seen;

    if (!whole && (p->liveSerial != seen.liveSerial)) {
        for (uint8_t cc = 0; cc < 127; cc++) {
            if (p->ch1[cc] != seen.ch1[cc]) {
                gView.ch1[cc] = p->ch1[cc];

                for (uint32_t u = 0; u < gUndoTop; u++) {
                    gUndo[u].stored[eStoreCh1][cc] = p->ch1[cc];
                }
            }
        }

        for (uint8_t n = 1; n < HAKEN_MACROS; n++) {
            if (p->macro[n] != seen.macro[n]) {
                gView.macro[n] = p->macro[n];

                for (uint32_t u = 0; u < gUndoTop; u++) {
                    gUndo[u].macro[n] = p->macro[n];

                    if (n < 7) {
                        gUndo[u].stored[eStoreMacro][n] = (uint8_t)he_get(eStoreMacro, n);
                    }
                }
            }
        }

        gView.grid = (p->grid != seen.grid) ? p->grid : gView.grid;

        for (int st = eStoreConv; st < eStores; st++) {   // the same field of all three
            size_t              at  = (size_t)((const uint8_t *)bytes_of((tHakenStore)st) - (const uint8_t *)&gView);
            const tHakenBytes * now = (const tHakenBytes *)((const uint8_t *)p + at);
            const tHakenBytes * was = (const tHakenBytes *)((const uint8_t *)&seen + at);

            if (memcmp(now, was, sizeof(*now)) != 0) {
                *bytes_of((tHakenStore)st) = *now;

                for (uint32_t u = 0; u < gUndoTop; u++) {
                    for (uint8_t id = 0; id < he_store_size((tHakenStore)st); id++) {
                        gUndo[u].stored[st][id] = (uint8_t)he_get((tHakenStore)st, id);
                    }
                }
            }
        }

        synthlib_request_redraw();
    }
    seen = *p;
}

static void set_cell(int r, int c, uint8_t value, uint16_t digits) {
    tHakenMessage m;

    if ((r < 0) || (c < 0)) {
        return;
    }
    before_edit();
    haken_message_clear(&m);

    if (value == kHakenMatDec) {
        haken_matrix_decimal(&m, (uint8_t)r, (uint8_t)c, digits);
    } else {
        haken_matrix_cell(&m, (uint8_t)r, (uint8_t)c, value);
    }
    send(&m);
    gView.matrix[r][c] = value;
    gView.matDec[r][c] = (value == kHakenMatDec) ? digits : 0;

    if ((value >= 1) && (value < HAKEN_FORMULAS) && !gView.formulaRead[value]) {
        haken_midi_request_formula(value);
    }
}

static void toggle_mute(int r, int c) {
    tHakenMessage m;
    bool          muted = !cell_muted(r, c);

    if ((r < 0) || (c < 0) || (cell_value(r, c) == 0)) {
        return;
    }
    before_edit();
    haken_message_clear(&m);
    haken_matrix_mute(&m, (uint8_t)r, (uint8_t)c, muted);
    send(&m);
    gView.matrix[r][c] = (uint8_t)(cell_value(r, c) | (muted ? kHakenMatMuted : 0));
}

// notes §6: a formula id, or a sign and a magnitude; FormSel goes first unless a drag already sent it
static bool gFormSelSent;

static void poke_formula(uint8_t id, uint8_t value, int negId, bool negative) {
    tHakenMessage m;

    before_edit();
    haken_message_clear(&m);

    if (!gFormSelSent) {
        haken_cc(&m, kHakenCh16, kHakenCcFormSel, (uint8_t)gFormula);
        gFormSelSent = panel_dragging();
    }
    haken_cc(&m, kHakenCh16, kHakenCcStream, kHakenStreamForm);

    if (negId >= 0) {
        haken_stream_pair(&m, (uint8_t)negId, negative ? 1 : 0);
        gView.formula[gFormula][negId] = negative ? 1 : 0;
    }
    haken_stream_pair(&m, id, value);
    send(&m);
    gView.formula[gFormula][id] = value;
    gEditedAt[gFormula]         = now_s();
    gReadBackDue[gFormula]      = true;
}

static void write_formula(uint8_t f, const uint8_t * record) {   // only what differs from the one we have read
    tHakenMessage m;
    uint32_t      pairs = 0;

    before_edit();
    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcFormSel, f);
    haken_cc(&m, kHakenCh16, kHakenCcStream, kHakenStreamForm);

    for (uint8_t id = 0; id < 127; id++) {
        if (!gView.formulaRead[f] || (gView.formula[f][id] != record[id])) {
            haken_stream_pair(&m, id, record[id]);
            pairs++;
        }
    }

    if (pairs == 0) {
        return;
    }
    send(&m);
    memcpy(gView.formula[f], record, sizeof(gView.formula[f]));
    gView.formulaRead[f] = true;
    gEditedAt[f]         = now_s();
    gReadBackDue[f]      = true;
}

static void set_cell_whole(int r, int c, uint8_t cell, uint16_t digits) {   // its mute with it
    set_cell(r, c, cell & (uint8_t) ~kHakenMatMuted, digits);

    if ((cell & kHakenMatMuted) && (cell_value(r, c) != 0)) {
        toggle_mute(r, c);
    }
}

static void set_more_macros(const double * to) {   // m7 to m48
    tHakenMessage m;

    haken_message_clear(&m);

    for (uint32_t n = 7; n < HAKEN_MACROS; n++) {
        if (fabs(gView.macro[n] - to[n]) > 0.00006) {
            haken_macro(&m, n, to[n]);
            gView.macro[n] = to[n];
        }
    }

    if (m.length > 0) {
        send(&m);
    }
}

static void go_to(const tBefore * b) {   // sends what differs
    gTogether++;
    set_more_macros(b->macro);

    for (int r = 0; r < HAKEN_ROWS; r++) {
        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            if ((gView.matrix[r][c] != b->matrix[r][c]) || (gView.matDec[r][c] != b->matDec[r][c])) {
                set_cell_whole(r, c, b->matrix[r][c], b->matDec[r][c]);
            }
        }
    }

    for (int st = 0; st < eStores; st++) {
        tHakenPoke pokes[128];
        uint32_t   n = 0;

        for (uint8_t id = 0; id < he_store_size((tHakenStore)st); id++) {
            if (((st != eStoreCh1) || he_ch1_is_setting(id)) && ((st != eStoreMacro) || (id > 0))) {
                pokes[n++] = (tHakenPoke){
                    id, b->stored[st][id]
                };
            }
        }

        he_set_many((tHakenStore)st, pokes, n);
    }

    he_set_text(false, b->conText);
    he_set_text(true, b->name);

    for (uint8_t f = 1; f < HAKEN_FORMULAS; f++) {
        if (b->formulaRead[f] && gView.formulaRead[f] && (memcmp(gView.formula[f], b->formula[f], 127) != 0)) {
            write_formula(f, b->formula[f]);
        }
    }

    gTogether--;
}

void he_sound(tHakenSound * out) {
    keep_view(out);
}

bool he_sound_complete(void) {
    bool taken[HAKEN_FORMULAS];

    if (!gHaveView) {
        return false;
    }
    mw_taken(in_words(), taken);

    for (uint32_t f = 1; f < HAKEN_FORMULAS; f++) {
        if (taken[f] && !gView.formulaRead[f]) {
            return false;
        }
    }

    return true;
}

void he_become(const tHakenSound * to) {
    one_step_begin();

    for (uint8_t f = 1; f < HAKEN_FORMULAS; f++) {   // first, so that no cell asks for one
        if (to->formulaRead[f]) {
            write_formula(f, to->formula[f]);
        }
    }

    go_to(to);
    one_step_end();
}

static bool can_undo(void) {
    return gUndoCount > 0;
}

static bool can_redo(void) {
    return gUndoCount < gUndoTop;
}

// each slot swaps with the present, so the same array holds the way back
static void swap_with(tBefore * slot) {
    static tBefore now;
    static tBefore to;

    to    = *slot;
    keep_view(&now);
    go_to(&to);
    *slot = now;
    synthlib_request_redraw();
}

void haken_editor_undo(void) {
    if (can_undo()) {
        swap_with(&gUndo[--gUndoCount]);
    }
}

void haken_editor_redo(void) {
    if (can_redo()) {
        swap_with(&gUndo[gUndoCount++]);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Drawing helpers

static void text_at(double x, double y, double h, tRgb colour, const char * s) {
    set_rgb_colour(colour);
    render_text(mainArea, (tRectangle){{x, y}, {0.0, h}}, s);
}

static double fitted_height(const char * s, double h, double width) {
    while ((h > 5.0) && (get_text_width(s, h, eNoCache) > width)) {
        h -= 0.5;
    }
    return h;
}

static void text_centred(tRectangle r, double h, tRgb colour, const char * s) {
    double fh = fitted_height(s, h, r.size.w - 1.0);
    double w  = get_text_width(s, fh, eNoCache);

    text_at(r.coord.x + ((r.size.w - w) / 2.0), r.coord.y + ((r.size.h - fh) / 2.0), fh, colour, s);
}

static void fill(tRectangle r, tRgb colour) {
    set_rgb_colour(colour);
    render_rectangle(mainArea, r);
}

static void outline(tRectangle r, tRgb colour, double thickness) {
    double x0 = r.coord.x, y0 = r.coord.y, x1 = r.coord.x + r.size.w, y1 = r.coord.y + r.size.h;

    set_rgb_colour(colour);
    render_line(mainArea, (tCoord){x0, y0}, (tCoord){x1, y0}, thickness);
    render_line(mainArea, (tCoord){x1, y0}, (tCoord){x1, y1}, thickness);
    render_line(mainArea, (tCoord){x1, y1}, (tCoord){x0, y1}, thickness);
    render_line(mainArea, (tCoord){x0, y1}, (tCoord){x0, y0}, thickness);
}

// Buttons a page draws: pressed while held, acting on the release (notes §9)
typedef struct {
    tRectangle at;
    void (*act)(void);
} tPageButton;

static tPageButton gButtons[BUTTONS_MAX];
static uint32_t    gButtonCount;
static void        (*gButtonDown)(void);
static tRectangle  gButtonDownAt;

static double button(double x, double y, double w, const char * text, tRgb face, void (*act)(void)) {     // act NULL: greyed; the x after it
    tRectangle r = {{x, y}, {w, BUTTON_H}};
    double     h = fitted_height(text, SMALL_H + 1.0, w - 4.0);

    draw_button(mainArea, r, "", ((act != NULL) && (gButtonDown == act)) ? synthlib_button_held_colour(face) : face);
    text_at(x + DRAW_BUTTON_MARGIN + ((w - get_text_width(text, h, eNoCache)) / 2.0), y + DRAW_BUTTON_MARGIN + ((BUTTON_H - h) / 2.0), h,
            (act != NULL) ? (tRgb)RGB_BLACK : (tRgb)RGB_GREY_5, text);

    if ((act != NULL) && (gButtonCount < BUTTONS_MAX)) {
        gButtons[gButtonCount++] = (tPageButton){
            draw_button_bounds(r), act
        };
    }
    help_tip(draw_button_bounds(r), text, help_button(text));
    return x + w + (2.0 * DRAW_BUTTON_MARGIN) + 6.0;
}

static void draw_undo(tRectangle area) {   // beside the page tabs, on every page
    double x = area.coord.x + area.size.w - 110.0;

    gButtonCount = 0;
    x            = button(x, area.coord.y - 32.0, 44.0, "UNDO", (tRgb)RGB_GREY_7, can_undo() ? haken_editor_undo : NULL);
    (void)button(x, area.coord.y - 32.0, 44.0, "REDO", (tRgb)RGB_GREY_7, can_redo() ? haken_editor_redo : NULL);
}

static bool button_press(tCoord at) {
    for (uint32_t i = 0; i < gButtonCount; i++) {
        if (within_rectangle(at, gButtons[i].at)) {
            gButtonDown   = gButtons[i].act;
            gButtonDownAt = gButtons[i].at;
            return true;
        }
    }

    return false;
}

static bool button_release(tCoord at) {   // true: it was a button's
    void (*act)(void) = gButtonDown;

    gButtonDown = NULL;

    if ((act != NULL) && within_rectangle(at, gButtonDownAt)) {
        act();
    }
    return act != NULL;
}

// ---------------------------------------------------------------------------------------------------------------
// Menus: one at a time, choosing a value (notes §5)

#define MENU_MAX    (130)

static tMenuItem gMenuItems[MENU_MAX + 1];
static void      (*gMenuPick)(uint32_t value);

static void menu_action(int index) {
    if (gMenuPick != NULL) {
        gMenuPick(gContextMenu.items[index].param);
    }
    gMenuPick = NULL;
    synthlib_request_redraw();
}

// values NULL: the names are indexed by value
static void open_menu(tCoord at, const char *const * names, const uint8_t * values, uint32_t count, int current, void (*pick)(uint32_t)) {
    uint32_t n = 0;

    for (uint32_t i = 0; (i < count) && (n < MENU_MAX); i++) {
        uint32_t value = (values != NULL) ? values[i] : i;

        if ((names[value] == NULL) || (names[value][0] == '\0')) {
            continue;
        }
        gMenuItems[n++] = (tMenuItem){
            .label = names[value], .colour = ((int)value == current) ? kColourSelected : (tRgb)RGB_SECTION_PLUGIN, .action = menu_action, .param = value
        };
    }

    gMenuItems[n] = (tMenuItem){
        0
    };
    gMenuPick     = pick;
    open_context_menu(at, gMenuItems, (n + 15) / 16, 0.0);
}

static void open_long_menu(tRectangle under, const char *const * names, uint32_t count, void (*pick)(uint32_t)) {   // whole sentences: fewer, longer columns
    open_menu((tCoord){under.coord.x, under.coord.y + under.size.h}, names, NULL, count, -1, pick);
    open_context_menu((tCoord){under.coord.x, under.coord.y + under.size.h}, gMenuItems, (count + 23) / 24, 0.0);
}

// ---------------------------------------------------------------------------------------------------------------
// Lent to the other pages (hakenShared.h)

const tHakenPreset * he_view(void) {
    return &gView;
}

bool he_have_view(void) {
    return gHaveView;
}

void he_one_step_begin(void) {
    one_step_begin();
}

void he_one_step_end(void) {
    one_step_end();
}

tRgb he_ink(tHakenInk ink) {
    const tRgb kInks[] = {kColourText, kColourDim, kColourHeading, kColourSelected, kColourConstant, kColourChip, kColourGrid};

    return kInks[ink];
}

void he_text(double x, double y, double h, tRgb colour, const char * s) {
    text_at(x, y, h, colour, s);
}

void he_text_fitted(double x, double y, double h, double width, tRgb colour, const char * s) {
    double fh = fitted_height(s, h, width);

    text_at(x, y + ((h - fh) / 2.0), fh, colour, s);
}

void he_text_centred(tRectangle r, double h, tRgb colour, const char * s) {
    text_centred(r, h, colour, s);
}

void he_fill(tRectangle r, tRgb colour) {
    fill(r, colour);
}

void he_outline(tRectangle r, tRgb colour, double thickness) {
    outline(r, colour, thickness);
}

double he_button(double x, double y, double w, const char * text, bool lit, void (*act)(void)) {
    return button(x, y, w, text, lit ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_GREY_7, act);
}

void he_draw_undo(tRectangle area) {
    draw_undo(area);
}

bool he_button_press(tCoord at) {
    return button_press(at);
}

bool he_button_release(tCoord at) {
    return button_release(at);
}

void he_menu(tCoord at, const char *const * names, uint32_t count, int current, void (*pick)(uint32_t)) {
    open_menu(at, names, NULL, count, current, pick);
}

// ---------------------------------------------------------------------------------------------------------------
// Watching a formula's value (notes §16)

#define WATCH_AGAIN_S    (1.0)

static bool     gWatching;
static uint32_t gWatched;      // the formula asked for, 0: none
static double   gWatchAsked;

static void watch_stop(void) {
    tHakenMessage m;

    if (gWatched != 0) {
        haken_message_clear(&m);
        haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatNoFloat);
        haken_midi_send(&m);
    }
    gWatched = 0;
}

static bool watch_point(int * row, int * column) {   // somewhere the formula is used, and not muted for choice
    bool found = false;

    for (int r = 0; r < HAKEN_ROWS; r++) {
        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            if ((cell_value(r, c) == gFormula) && (!found || !cell_muted(r, c))) {
                *row    = r;
                *column = c;
                found   = true;

                if (!cell_muted(r, c)) {
                    return true;
                }
            }
        }
    }

    return found;
}

static void watch_tick(void) {
    tHakenMessage m;
    double        value, age;
    int           r = 0, c = 0;

    if (!gWatching || !on_screen() || (panel_page() != PAGE_FORMULAS) || transfer_running()) {
        watch_stop();
        return;
    }

    if (panel_dragging() || !gHaveView || (gAskingCount > 0) || (gQueueNext < gQueueCount)) {
        return;
    }

    if ((gWatched != gFormula) && !watch_point(&r, &c)) {
        watch_stop();
        return;
    }
    (void)haken_midi_watched(&value, &age);

    if ((gWatched == gFormula) && ((age < WATCH_AGAIN_S) || ((now_s() - gWatchAsked) < WATCH_AGAIN_S))) {
        return;
    }

    if (watch_point(&r, &c)) {   // asked again whenever it falls silent: an edit may have ended it
        haken_message_clear(&m);
        haken_cc(&m, kHakenCh16, kHakenCcRow, (uint8_t)r);
        haken_cc(&m, kHakenCh16, kHakenCcCol, (uint8_t)c);
        haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatSelPos);
        haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatFormFloat);
        haken_midi_send(&m);
        gWatched     = gFormula;
        gWatchAsked  = now_s();
        gFormSelSent = false;
    }
}

static void act_watch(void) {
    gWatching = !gWatching;
}

static void draw_watch(double x, double y) {
    char   text[48];
    double value = 0.0, age = 0.0;
    int    r, c;
    bool   can = watch_point(&r, &c);

    x = button(x, y, 52.0, gWatching ? "WATCHING" : "WATCH", gWatching ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_GREY_7, can ? act_watch : NULL);

    if (gWatching && can) {
        if ((gWatched == gFormula) && haken_midi_watched(&value, &age)) {
            snprintf(text, sizeof(text), "%.4f", value);
        } else {
            snprintf(text, sizeof(text), "...");
        }
        text_at(x, y + 2.0, TEXT_H + 1.0, kColourConstant, text);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The formula list (notes §8)

static tRectangle gListRect;

static void formula_tip(tRectangle cell, uint32_t f, bool used, bool has) {
    char name[16], words[MW_TEXT];

    if (!tooltip_wanted(cell)) {
        return;
    }
    snprintf(name, sizeof(name), "Formula ");
    formula_name(f, name + strlen(name), sizeof(name) - strlen(name));
    mw_formula_words(&gWords, (int)f, words, sizeof(words));
    help_tip(cell, name, (used && (words[0] != '\0')) ? words : (used ? "The matrix uses it." : (has ? "Written, but nothing in the matrix uses it." : "Free.")));
}

static void draw_formula_list(tRectangle r, bool showSelected) {
    char name[8];

    gListRect = r;
    text_at(r.coord.x, r.coord.y, SMALL_H, kColourDim, "FORMULAS");

    for (uint32_t f = 1; f < HAKEN_FORMULAS; f++) {
        uint32_t   col  = (f - 1) / 22;
        uint32_t   row  = (f - 1) % 22;
        tRectangle cell = {{r.coord.x + (col * (r.size.w / 2.0)), r.coord.y + 12.0 + (row * LIST_ROW_H)}, {(r.size.w / 2.0) - 2.0, LIST_ROW_H - 1.0}};
        bool       used = formula_in_matrix(f);
        bool       has  = used || gView.thumbKnown[f];

        fill(cell, (showSelected && (f == gFormula)) ? (tRgb){0.45, 0.20, 0.17}
                                                                                : kColourChip);
        formula_name(f, name, sizeof(name));
        text_centred(cell, SMALL_H + 1.0, used ? kColourFormula : (has ? kColourText : (tRgb){0.38, 0.38, 0.40}), name);
        formula_tip(cell, f, used, has);
    }
}

static int formula_list_hit(tCoord at) {
    double x = at.x - gListRect.coord.x;
    double y = at.y - (gListRect.coord.y + 12.0);

    if ((x < 0.0) || (x >= gListRect.size.w) || (y < 0.0) || (y >= (22.0 * LIST_ROW_H))) {
        return 0;
    }
    return (int)(((x >= (gListRect.size.w / 2.0)) ? 22 : 0) + (int)(y / LIST_ROW_H) + 1);
}

// ---------------------------------------------------------------------------------------------------------------
// The matrix page (notes §4)

static double             gColX[HAKEN_COLUMNS];
static double             gRowY[HAKEN_ROWS];
static double             gCellW, gCellH;
static tRectangle         gGridRect;
static double             gHeadY;

typedef struct {
    int          first, last;   // columns
    const char * kind;          // what a click on its heading chooses
    int          index;         // osc/filter, bank or SG number
} tColumnGroup;

static const tColumnGroup kGroups[]      = {
    { 0, 10, "master", 0},
    {12, 14, "oscfil", 1}, {15, 17, "oscfil", 2}, {18, 20, "oscfil", 3}, {21, 23, "oscfil", 4}, {24, 26, "oscfil", 5},
    {27, 34, "bank",   0}, {35, 42, "bank",   1}, {43, 50, "bank",   2},
    {51, 52, "sg",     1}, {53, 54, "sg",     2}, {55, 56, "sg",     3}, {57, 58, "sg",     4}, {59, 60, "sg",     5},
};
#define GROUPS    (sizeof(kGroups) / sizeof(kGroups[0]))

static const int          kRowGroupEnd[] = {0, 5, 8, 10, 12, 15, 16}; // last row of each group

static bool               gUsedOnly;                                  // only the parts this sound uses

static bool group_shown(uint32_t g) {
    return !gUsedOnly || (g == 0) || mw_block_used(&gWords, mw_block_of_column(kGroups[g].first));
}

static bool row_used(int row) {
    for (int c = 0; c < HAKEN_COLUMNS; c++) {
        if (cell_value(row, c) != 0) {
            return true;
        }
    }

    return false;
}

static bool row_shown(int r) {   // a part's own row stays with its columns
    if (!gUsedOnly || row_used(r) || (r == 13) || (r >= 15)) {
        return true;
    }
    return (r >= 1) && (r <= 8) && mw_block_used(&gWords, mw_block_of_row(r));
}

static void layout_matrix(tRectangle area) {
    double width = area.size.w - ROW_LABEL_W - LIST_W - 12.0, height = area.size.h - HEAD_H - 44.0;
    double x, y;
    int    groups = 0, columns = 0, rows = 0;

    for (uint32_t g = 0; g < GROUPS; g++) {
        groups  += group_shown(g) ? 1 : 0;
        columns += group_shown(g) ? (kGroups[g].last - kGroups[g].first + 1) : 0;
    }

    for (int r = 0; r < HAKEN_ROWS; r++) {
        rows += row_shown(r) ? 1 : 0;
    }

    gCellW    = (width - ((groups - 1) * GROUP_GAP)) / columns;
    gCellW    = (gCellW > (gUsedOnly ? 36.0 : 18.0)) ? (gUsedOnly ? 36.0 : 18.0) : gCellW;
    gCellH    = (height - (6.0 * GROUP_GAP)) / rows;
    gCellH    = !gUsedOnly ? CELL_H : ((gCellH > 22.0) ? 22.0 : ((gCellH < CELL_H) ? CELL_H : gCellH));
    gHeadY    = area.coord.y;
    x         = area.coord.x + ROW_LABEL_W;

    for (int c = 0; c < HAKEN_COLUMNS; c++) {
        gColX[c] = -1.0;    // not drawn; the separator column never is
    }

    for (uint32_t g = 0; g < GROUPS; g++) {
        if (!group_shown(g)) {
            continue;
        }

        for (int c = kGroups[g].first; c <= kGroups[g].last; c++) {
            gColX[c] = x;
            x       += gCellW;
        }

        x += GROUP_GAP;
    }

    y         = area.coord.y + HEAD_H;

    for (int r = 0, g = 0; r < HAKEN_ROWS; r++) {
        gRowY[r] = row_shown(r) ? y : -1000.0;
        y       += row_shown(r) ? gCellH : 0.0;

        if (r == kRowGroupEnd[g]) {
            y += GROUP_GAP;
            g++;
        }
    }

    gGridRect = (tRectangle){{
                                 area.coord.x + ROW_LABEL_W, area.coord.y + HEAD_H
                             }, {
                                 x - GROUP_GAP - (area.coord.x + ROW_LABEL_W), y - GROUP_GAP - (area.coord.y + HEAD_H)
                             }
    };

    if ((gSelRow >= 0) && ((gRowY[gSelRow] < 0.0) || (gColX[gSelCol] < 0.0))) {
        gSelRow = gSelCol = -1;
    }
}

static uint8_t oscfil_type(int n) {
    uint8_t t = gView.matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(n)];

    return (t < OSCFIL_TYPES) ? t : 0;
}

static const char * bank_name(int bank) {
    uint8_t t = gView.matPoke[kHakenMatPokeBankA + bank];

    if (bank == 2) {
        return (t < (sizeof(kBankCType) / sizeof(kBankCType[0]))) ? kBankCType[t] : "?";
    }
    return (t < (sizeof(kBankType) / sizeof(kBankType[0]))) ? kBankType[t] : "?";
}

static const char * const * oscfil_options(uint8_t type, uint32_t * count) {
    switch (type) {
        case kHakenOscPwm:      *count = 2;
            return kPwmOpt;

        case kHakenOscPhaseGen: *count = 4;
            return kPhaseOpt;

        case kHakenOscJenny:    *count = 4;
            return kJennyOpt;

        case kHakenFilLadder:   *count = 2;
            return kLadderOpt;

        default:

            if ((type >= kHakenFilLowPass) && (type <= kHakenFilHighPass1)) {
                *count = 4;
                return kCascade;
            }
            *count                     = 0;
            return NULL;
    }
}

static void row_label(int r, char * out, size_t size) {
    uint8_t t1 = gView.matPoke[106];
    uint8_t t2 = gView.matPoke[107];

    if (r == 0) {
        snprintf(out, size, "Noise");
    } else if (r <= 5) {
        snprintf(out, size, "%d %s", r, kOscFilShort[oscfil_type(r)]);
    } else if (r <= 8) {
        snprintf(out, size, "%c %s", (char)('A' + r - 6), bank_name(r - 6));
    } else if (r <= 10) {
        snprintf(out, size, "%s", kRow1Label[(t1 < 3) ? t1 : 0][r - 9]);
    } else if (r <= 12) {
        snprintf(out, size, "%s", kRow2Label[(t2 < 5) ? t2 : 0][r - 11]);
    } else if (r <= 14) {
        snprintf(out, size, "Direct +");
    } else if (r == 15) {
        snprintf(out, size, "Direct -");
    } else {
        snprintf(out, size, "Multiply");
    }
}

static void column_label(int c, char * out, size_t size) {
    snprintf(out, size, "%s", (c == 1) ? "SR" : mw_input(&gWords, c)->symbol);
}

static void column_long_name(int c, char * out, size_t size) {
    mw_input_name(&gWords, c, out, size);
}

static void cell_text(int r, int c, char * out, size_t size) {
    uint8_t v = cell_value(r, c);

    if ((v >= 1) && (v <= 44)) {
        formula_name(v, out, size);
    } else if ((v >= 45) && (v <= 48)) {
        snprintf(out, size, "%c", "WXYZ"[v - 45]);
    } else if (v == kHakenMatDec) {
        char digits[8];
        int  n;

        snprintf(digits, sizeof(digits), "%04u", gView.matDec[r][c]);

        for (n = 4; (n > 2) && (digits[n - 1] == '0'); n--) {
        }

        digits[n] = '\0';
        snprintf(out, size, ".%s", digits);
    } else if ((v >= 50) && (v <= 58)) {
        snprintf(out, size, "%d", v - 49);
    } else if (v == 59) {
        snprintf(out, size, "^2");
    } else if (v == 60) {
        snprintf(out, size, "^3");
    } else if (v == 0) {
        out[0] = '\0';
    } else {
        snprintf(out, size, "%u", v);
    }
}

static bool column_used(int c) {
    for (int r = 0; r < HAKEN_ROWS; r++) {
        if (cell_value(r, c) != 0) {
            return true;
        }
    }

    return false;
}

static const char * group_help(const tColumnGroup * grp) {
    if (strcmp(grp->kind, "master") == 0) {
        return "What is heard, and the effects: convolution, the recirculator and the dry sound.";
    }

    if (strcmp(grp->kind, "oscfil") == 0) {
        return help_part(kOscFilType[oscfil_type(grp->index)]);
    }
    return help_part((strcmp(grp->kind, "bank") == 0) ? bank_name(grp->index) : kSgShort[gView.matPoke[HAKEN_MAT_POKE_SG_TYPE(grp->index)] & 3]);
}

static void column_tip(int c) {
    tRectangle       area = {{gColX[c], gHeadY + 15.0}, {gCellW, HEAD_H - 15.0}};
    const tMwInput * in   = mw_input(&gWords, c);
    char             name[96], text[112];

    if (tooltip_wanted(area)) {
        column_long_name(c, name, sizeof(name));
        snprintf(text, sizeof(text), "%s%s%s", name, (in->unit[0] != '\0') ? ", " : "", in->unit);
        help_tip(area, text, help_input(in));
    }
}

static void cell_tip(int r, int c, tRectangle cell) {   // notes §13: only where there is something
    char row[64], col[96], val[16], words[MW_TEXT], text[256];
    int  v = cell_value(r, c);

    if ((v == 0) || !tooltip_wanted(cell)) {
        return;
    }
    mw_row_name(&gWords, r, row, sizeof(row));
    column_long_name(c, col, sizeof(col));
    mw_amount_words(&gWords, r, c, val, sizeof(val));
    mw_formula_words(&gWords, (v < HAKEN_FORMULAS) ? v : 0, words, sizeof(words));
    snprintf(text, sizeof(text), "%s %s%s%s%s%s", row, (r <= 12) ? "x " : "", val, (words[0] != '\0') ? " = " : "", words, cell_muted(r, c) ? " (muted)" : "");
    help_tip(cell, col, text);
}

static void draw_headings(void) {
    char text[32];

    for (uint32_t g = 0; g < GROUPS; g++) {
        const tColumnGroup * grp = &kGroups[g];
        double               x0  = gColX[grp->first];
        double               w   = (gColX[grp->last] + gCellW) - x0;

        if (x0 < 0.0) {
            continue;
        }

        if (strcmp(grp->kind, "master") == 0) {
            snprintf(text, sizeof(text), "MASTER");
        } else if (strcmp(grp->kind, "oscfil") == 0) {
            uint8_t  t     = oscfil_type(grp->index);
            uint32_t count = 0;

            oscfil_options(t, &count);
            snprintf(text, sizeof(text), "%d %s", grp->index, kOscFilShort[t]);
        } else if (strcmp(grp->kind, "bank") == 0) {
            snprintf(text, sizeof(text), "%c %s", (char)('A' + grp->index), bank_name(grp->index));
        } else {
            uint8_t t = gView.matPoke[HAKEN_MAT_POKE_SG_TYPE(grp->index)] & 3;

            snprintf(text, sizeof(text), "SG%d %s", grp->index, kSgShort[t]);
        }
        text_centred((tRectangle){{x0, gHeadY}, {w, 12.0}}, TEXT_H, kColourHeading, text);
        help_tip((tRectangle){{x0, gHeadY}, {w, 15.0}}, text, group_help(grp));
        set_rgb_colour((tRgb)RGB_GREY_5);
        render_line(mainArea, (tCoord){x0 + 1.0, gHeadY + 14.0}, (tCoord){x0 + w - 1.0, gHeadY + 14.0}, 1.0);

        for (int c = grp->first; c <= grp->last; c++) {
            column_label(c, text, sizeof(text));
            text_centred((tRectangle){{gColX[c], gHeadY + 16.0}, {gCellW, 12.0}}, SMALL_H, (c == gSelCol) ? kColourSelected : (column_used(c) ? kColourText : kColourDim), text);
            column_tip(c);
        }
    }
}

static uint8_t  gCopied;          // a cell's value, for PASTE
static uint16_t gCopiedDigits;
static void open_cell_menu(int r, int c);

static bool selected(void) {
    return (gSelRow >= 0) && (gSelCol >= 0);
}

static void act_used(void) {
    gUsedOnly = !gUsedOnly;
}

static void act_choose(void) {
    open_cell_menu(gSelRow, gSelCol);
}

static void act_mute(void) {
    toggle_mute(gSelRow, gSelCol);
}

static void act_clear(void) {
    set_cell(gSelRow, gSelCol, 0, 0);
}

static void act_copy(void) {
    gCopied       = gView.matrix[gSelRow][gSelCol];
    gCopiedDigits = gView.matDec[gSelRow][gSelCol];
}

static void act_paste(void) {
    one_step_begin();
    set_cell_whole(gSelRow, gSelCol, gCopied, gCopiedDigits);
    one_step_end();
}

static void open_formula(int f) {
    gFormula = (uint32_t)f;

    if (!gView.formulaRead[f]) {
        haken_midi_request_formula((uint8_t)f);
    }
    panel_show(HAKEN_EDITOR_MODE, PAGE_FORMULAS);
}

static void act_open(void) {
    open_formula(cell_value(gSelRow, gSelCol));
}

static void act_connections(void) {
    connections_show(mw_block_of_column(gSelCol));
    panel_show(HAKEN_EDITOR_MODE, PAGE_CONNECTIONS);
}

static void draw_under(tRectangle area) {   // what the pointer or the selection is on, and what can be done to it (notes §4)
    int    r     = (gHoverRow >= 0) ? gHoverRow : gSelRow;
    int    c     = (gHoverRow >= 0) ? gHoverCol : gSelCol;
    double x = area.coord.x, y = gGridRect.coord.y + gGridRect.size.h + 8.0;
    double right = area.coord.x + area.size.w - LIST_W - 12.0;
    char   text[320], row[64], col[96], val[16], words[MW_TEXT];

    (void)button(right - 80.0, y - 3.0, 74.0, gUsedOnly ? "SHOW ALL" : "USED ONLY", gUsedOnly ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_GREY_7, act_used);

    if (!gHaveView) {
        text_at(x, y, TEXT_H, kColourHeading, "Waiting for the instrument's configuration...");
        return;
    }

    if ((r >= 0) && (c >= 0)) {
        uint8_t v = cell_value(r, c);

        mw_row_name(&gWords, r, row, sizeof(row));
        column_long_name(c, col, sizeof(col));
        mw_amount_words(&gWords, r, c, val, sizeof(val));
        mw_formula_words(&gWords, (v < HAKEN_FORMULAS) ? v : 0, words, sizeof(words));
        snprintf(text, sizeof(text), "%s  %s  %s %s%s%s%s%s", col, (r <= 12) ? "takes" : "is", row, (r <= 12) ? "x " : "", (v != 0) ? val : "nothing",
                 (words[0] != '\0') ? "  =  " : "", words, cell_muted(r, c) ? "  (muted)" : "");
        text_at(x, y, fitted_height(text, TEXT_H, right - x - 94.0), kColourText, text);
    } else {
        text_at(x, y, TEXT_H, kColourDim, "Each row's sound, times a cell's formula or number, goes into that column.");
    }
    y += 16.0;

    if (gDecimalEntry) {
        snprintf(text, sizeof(text), "Constant: .%s_   (Return to set, Esc to cancel)", gDecimal);
        text_at(x, y + 4.0, TEXT_H, kColourConstant, text);
    } else if (selected()) {
        uint8_t v = cell_value(gSelRow, gSelCol);

        x = button(x, y, 62.0, "CHOOSE...", (tRgb)RGB_GREY_7, act_choose);
        x = button(x, y, 48.0, cell_muted(gSelRow, gSelCol) ? "UNMUTE" : "MUTE", cell_muted(gSelRow, gSelCol) ? (tRgb)RGB_ORANGE_2 : (tRgb)RGB_GREY_7, (v != 0) ? act_mute : NULL);
        x = button(x, y, 40.0, "CLEAR", (tRgb)RGB_GREY_7, (v != 0) ? act_clear : NULL);
        x = button(x, y, 40.0, "COPY", (tRgb)RGB_GREY_7, (v != 0) ? act_copy : NULL);
        x = button(x, y, 40.0, "PASTE", (tRgb)RGB_GREY_7, (gCopied != 0) ? act_paste : NULL);
        x = button(x, y, 84.0, "OPEN FORMULA", (tRgb)RGB_GREY_7, ((v >= 1) && (v < HAKEN_FORMULAS)) ? act_open : NULL);
        (void)button(x, y, 80.0, "CONNECTIONS", (tRgb)RGB_GREY_7, act_connections);
    }
    text_at(area.coord.x, y + 20.0, SMALL_H, kColourDim,
            "Click a cell, then type A-V (' after it for A'-V'), W X Y Z, 1-9, or . and digits; Delete clears, Space mutes, + and - step, arrows move. "
            "Double-click a formula to edit it. Drag a cell to move it, Alt to copy. Click a heading to choose its type.");
}

static int gDragRow, gDragCol, gDropRow, gDropCol;

static void draw_drop(void) {   // where a dragged cell would land
    char       text[16];

    if ((gDropRow < 0) || (gDragRow < 0) || (gDropRow > 16)) {
        return;
    }
    tRectangle cell = {{gColX[gDropCol], gRowY[gDropRow]}, {gCellW - 1.0, gCellH - 1.0}};

    cell_text(gDragRow, gDragCol, text, sizeof(text));
    fill(cell, kColourAgain);
    text_centred(cell, TEXT_H, kColourText, text);
    outline(cell, kColourHeading, 1.5);
}

static void draw_matrix(tRectangle area) {
    char    text[64];
    uint8_t picked;

    (void)in_words();
    draw_undo(area);
    layout_matrix(area);
    draw_headings();
    picked = (gSelRow >= 0) ? cell_value(gSelRow, gSelCol) : 0;
    picked = (picked < HAKEN_FORMULAS) ? picked : 0;

    for (int r = 0; r < HAKEN_ROWS; r++) {
        if (gRowY[r] < 0.0) {
            continue;
        }
        row_label(r, text, sizeof(text));
        text_at(area.coord.x, gRowY[r] + ((gCellH - 9.0) / 2.0), fitted_height(text, SMALL_H + 1.0, ROW_LABEL_W - 4.0), (r == gSelRow) ? kColourSelected : kColourText, text);

        char name[64];

        mw_row_name(&gWords, r, name, sizeof(name));
        help_tip((tRectangle){{area.coord.x, gRowY[r]}, {ROW_LABEL_W, gCellH}}, name, help_row(r));

        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            if (gColX[c] < 0.0) {
                continue;
            }
            tRectangle cell  = {{gColX[c], gRowY[r]}, {gCellW - 1.0, gCellH - 1.0}};
            bool       cross = (r == gSelRow) || (c == gSelCol);
            bool       again = (picked != 0) && (cell_value(r, c) == picked);   // the formula in the cell chosen, elsewhere

            fill(cell, again ? kColourAgain : cross ? kColourCross : (((r + c) & 1) ? kColourGrid : kColourGridAlt));
            cell_text(r, c, text, sizeof(text));

            if (text[0] != '\0') {
                uint8_t v      = cell_value(r, c);
                tRgb    colour = (v <= 44) ? kColourFormula : ((v <= 48) ? kColourHeading : kColourConstant);

                text_centred(cell, TEXT_H, cell_muted(r, c) ? (tRgb){0.42, 0.42, 0.44}
                                                                                       : colour, text);

                if (cell_muted(r, c)) {
                    set_rgb_colour(kColourDim);
                    render_line(mainArea, (tCoord){cell.coord.x + 1.0, cell.coord.y + cell.size.h - 2.0}, (tCoord){cell.coord.x + cell.size.w - 1.0, cell.coord.y + 2.0}, 1.0);
                }
                cell_tip(r, c, cell);
            }
        }
    }

    if ((gSelRow >= 0) && (gSelCol >= 0)) {
        outline((tRectangle){{gColX[gSelCol] - 1.0, gRowY[gSelRow] - 1.0}, {gCellW + 1.0, gCellH + 1.0}}, kColourSelected, 1.5);
    }
    draw_drop();
    draw_formula_list((tRectangle){{area.coord.x + area.size.w - LIST_W, area.coord.y}, {LIST_W, area.size.h}}, false);

    draw_under(area);
}

// --- matrix input

static int    gDragRow = -1, gDragCol = -1;      // the cell the press was on (notes §17)
static int    gDropRow = -1, gDropCol = -1;      // and the one it has been dragged to
static bool   gMenuOnRelease;
static double gLastClickAt;
static int    gLastClickRow = -1, gLastClickCol = -1;
static int    gMenuRow, gMenuCol, gMenuIndex;

static bool matrix_cell_at(tCoord at, int * row, int * col) {
    for (int r = 0; r < HAKEN_ROWS; r++) {
        if ((at.y < gRowY[r]) || (at.y >= (gRowY[r] + gCellH))) {
            continue;
        }

        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            if ((gColX[c] >= 0.0) && (at.x >= gColX[c]) && (at.x < (gColX[c] + gCellW))) {
                *row = r;
                *col = c;
                return true;
            }
        }
    }

    return false;
}

static void end_decimal(bool commit) {
    if (gDecimalEntry && commit && (gDecimal[0] != '\0')) {
        char padded[DECIMAL_DIGITS + 1] = "0000";

        memcpy(padded, gDecimal, strlen(gDecimal));
        set_cell(gSelRow, gSelCol, kHakenMatDec, (uint16_t)atoi(padded));
    }
    gDecimalEntry = false;
    gDecimal[0]   = '\0';
}

static void pick_cell_value(uint32_t value) {
    if (value == 1000) {
        toggle_mute(gMenuRow, gMenuCol);
    } else {
        set_cell(gMenuRow, gMenuCol, (uint8_t)value, 0);
    }
}

static void open_cell_menu(int r, int c) {
    static char         names[62][NAME_LEN];
    static const char * labels[62];
    static uint8_t      values[62];
    uint32_t            n = 0;

    snprintf(names[n], NAME_LEN, "(clear)");
    values[n++] = 0;

    for (uint32_t f = 1; f <= 44; f++) {
        formula_name(f, names[n], NAME_LEN);
        values[n++] = (uint8_t)f;
    }

    for (uint32_t k = 0; k < 4; k++) {
        snprintf(names[n], NAME_LEN, "%c", "WXYZ"[k]);
        values[n++] = (uint8_t)(45 + k);
    }

    for (uint32_t k = 1; k <= 9; k++) {
        snprintf(names[n], NAME_LEN, "%u", k);
        values[n++] = (uint8_t)(49 + k);
    }

    snprintf(names[n], NAME_LEN, "x^2 of row");
    values[n++] = 59;
    snprintf(names[n], NAME_LEN, "x^3 of row");
    values[n++] = 60;

    // the menu takes names indexed by value, so lay them out that way
    static const char * byValue[61];

    for (uint32_t i = 0; i < 61; i++) {
        byValue[i] = "";
    }

    for (uint32_t i = 0; i < n; i++) {
        byValue[values[i]] = names[i];
    }

    (void)labels;
    gMenuRow    = r;
    gMenuCol    = c;
    open_menu((tCoord){gColX[c] + gCellW, gRowY[r]}, byValue, values, n, cell_value(r, c), pick_cell_value);
}

static void pick_oscfil_type(uint32_t v) {
    one_step_begin();
    set_mat_poke((uint8_t)HAKEN_MAT_POKE_OSCFIL_TYPE(gMenuIndex), (uint8_t)v);
    set_mat_poke((uint8_t)HAKEN_MAT_POKE_OSCFIL_OPT(gMenuIndex), 0);
    one_step_end();
}

static void pick_oscfil_option(uint32_t v) {
    if (v >= 100) {   // Extreme on or off
        set_mat_poke((uint8_t)(82 + gMenuIndex - 1), (uint8_t)(v - 100));
    } else {
        set_mat_poke((uint8_t)HAKEN_MAT_POKE_OSCFIL_OPT(gMenuIndex), (uint8_t)v);
    }
}

static void pick_bank_type(uint32_t v) {
    set_mat_poke((uint8_t)(kHakenMatPokeBankA + gMenuIndex), (uint8_t)v);
}

static void pick_sg_type(uint32_t v) {
    set_mat_poke((uint8_t)HAKEN_MAT_POKE_SG_TYPE(gMenuIndex), (uint8_t)v);
}

static void pick_row_type(uint32_t v) {
    set_mat_poke((uint8_t)gMenuIndex, (uint8_t)v);
}

static void open_oscfil_option_menu(int n, tCoord at) {
    static const char * names[102];
    static uint8_t      values[8];
    uint32_t            count = 0, k = 0;
    const char *const * opts = oscfil_options(oscfil_type(n), &count);
    uint8_t             type = oscfil_type(n);

    for (uint32_t i = 0; i < 102; i++) {
        names[i] = "";
    }

    for (uint32_t i = 0; i < count; i++) {
        names[i]    = opts[i];
        values[k++] = (uint8_t)i;
    }

    if ((type >= kHakenFilLowPass) && (type <= kHakenFilLadder)) {
        names[100]  = "Extreme off";
        names[101]  = "Extreme on (audio-rate)";
        values[k++] = 100;
        values[k++] = 101;
    }

    if (k == 0) {
        return;
    }
    gMenuIndex = n;
    open_menu(at, names, values, k, gView.matPoke[HAKEN_MAT_POKE_OSCFIL_OPT(n)], pick_oscfil_option);
}

static bool matrix_heading_press(tCoord at) {
    if ((at.y < gHeadY) || (at.y >= (gHeadY + HEAD_H))) {
        return false;
    }
    bool typeRow = at.y < (gHeadY + 15.0);

    for (uint32_t g = 0; g < GROUPS; g++) {
        const tColumnGroup * grp = &kGroups[g];
        double               x0  = gColX[grp->first];
        double               x1  = gColX[grp->last] + gCellW;
        tCoord               to  = {x0, gHeadY + HEAD_H};

        if ((x0 < 0.0) || (at.x < x0) || (at.x >= x1)) {
            continue;
        }
        gMenuIndex = grp->index;

        if (strcmp(grp->kind, "oscfil") == 0) {
            if (typeRow) {
                open_menu(to, kOscFilType, NULL, OSCFIL_TYPES, oscfil_type(grp->index), pick_oscfil_type);
            } else {
                open_oscfil_option_menu(grp->index, to);
            }
        } else if ((strcmp(grp->kind, "bank") == 0) && !typeRow) {   // notes §17: its settings
            haken_pages_show_bank(grp->index);
        } else if ((strcmp(grp->kind, "master") == 0) && !typeRow && (at.x >= gColX[4]) && (at.x < (gColX[5] + gCellW))) {
            gMenuIndex = (at.x < gColX[5]) ? 3 : 4;
            open_menu(to, kReciDial, NULL, 7, gView.matPoke[gMenuIndex], pick_row_type);
        } else if (strcmp(grp->kind, "master") == 0) {
            panel_show(HAKEN_EDITOR_MODE, PAGE_MASTER);
        } else if (strcmp(grp->kind, "bank") == 0) {
            const uint8_t * values = (grp->index == 0) ? kBankAValues : ((grp->index == 1) ? kBankBValues : kBankCValues);
            uint32_t        count  = (grp->index == 0) ? sizeof(kBankAValues) : ((grp->index == 1) ? sizeof(kBankBValues) : sizeof(kBankCValues));

            open_menu(to, (grp->index == 2) ? kBankCType : kBankType, values, count, gView.matPoke[kHakenMatPokeBankA + grp->index], pick_bank_type);
        } else if (strcmp(grp->kind, "sg") == 0) {
            open_menu(to, kSgType, NULL, 4, gView.matPoke[HAKEN_MAT_POKE_SG_TYPE(grp->index)] & 3, pick_sg_type);
        }
        return true;
    }

    return false;
}

static bool matrix_row_label_press(tCoord at) {
    if ((at.x < (gGridRect.coord.x - ROW_LABEL_W)) || (at.x >= gGridRect.coord.x)) {
        return false;
    }

    for (int r = 0; r < HAKEN_ROWS; r++) {
        tCoord to = {gGridRect.coord.x, gRowY[r]};

        if ((at.y < gRowY[r]) || (at.y >= (gRowY[r] + gCellH))) {
            continue;
        }

        if ((r >= 1) && (r <= 5)) {
            gMenuIndex = r;
            open_menu(to, kOscFilType, NULL, OSCFIL_TYPES, oscfil_type(r), pick_oscfil_type);
        } else if ((r >= 6) && (r <= 8)) {
            const uint8_t * values = (r == 6) ? kBankAValues : ((r == 7) ? kBankBValues : kBankCValues);
            uint32_t        count  = (r == 6) ? sizeof(kBankAValues) : ((r == 7) ? sizeof(kBankBValues) : sizeof(kBankCValues));

            gMenuIndex = r - 6;
            open_menu(to, (r == 8) ? kBankCType : kBankType, values, count, gView.matPoke[kHakenMatPokeBankA + r - 6], pick_bank_type);
        } else if ((r == 9) || (r == 10)) {
            gMenuIndex = 106;
            open_menu(to, kRowTyp1, NULL, 3, gView.matPoke[106], pick_row_type);
        } else if ((r == 11) || (r == 12)) {
            gMenuIndex = 107;
            open_menu(to, kRowTyp2, NULL, 5, gView.matPoke[107], pick_row_type);
        }
        return true;
    }

    return false;
}

static bool matrix_press(tCoord at) {
    if (button_press(at)) {
        end_decimal(true);
        return true;
    }
    int    r, c;
    int    f      = formula_list_hit(at);

    if (f > 0) {
        gFormula = (uint32_t)f;
        panel_show(HAKEN_EDITOR_MODE, PAGE_FORMULAS);
        return true;
    }

    if (matrix_heading_press(at) || matrix_row_label_press(at)) {
        return true;
    }

    if (!matrix_cell_at(at, &r, &c)) {
        return false;
    }
    double now    = now_s();
    bool   again  = (r == gLastClickRow) && (c == gLastClickCol) && ((now - gLastClickAt) < DOUBLE_CLICK_S);
    bool   chosen = (r == gSelRow) && (c == gSelCol);

    end_decimal(true);
    gLastClickAt   = now;
    gLastClickRow  = r;
    gLastClickCol  = c;

    if (again && (cell_value(r, c) >= 1) && (cell_value(r, c) <= 44)) {   // to the formula
        gFormula = cell_value(r, c);
        panel_show(HAKEN_EDITOR_MODE, PAGE_FORMULAS);
        return true;
    }
    gDragRow       = r;
    gDragCol       = c;
    gDropRow       = -1;
    gMenuOnRelease = chosen && !again;

    if (gMenuOnRelease) {
        return true;
    }
    gSelRow        = r;
    gSelCol        = c;
    gPrimeRow      = -1;

    if ((cell_value(r, c) >= 1) && (cell_value(r, c) <= 44)) {
        gFormula = cell_value(r, c);
    }
    synthlib_request_redraw();
    return true;
}

static void matrix_drag(tCoord at) {
    int r = -1, c = -1;

    if ((gDragRow < 0) || (cell_value(gDragRow, gDragCol) == 0)) {
        return;
    }

    if (!matrix_cell_at(at, &r, &c) || ((r == gDragRow) && (c == gDragCol))) {
        r = -1;
        c = -1;
    }
    gMenuOnRelease = gMenuOnRelease && (r < 0);

    if ((r != gDropRow) || (c != gDropCol)) {
        gDropRow = r;
        gDropCol = c;
        synthlib_request_redraw();
    }
}

static void matrix_release(tCoord at) {
    int r = gDragRow, c = gDragCol;

    (void)button_release(at);

    if (gMenuOnRelease && (r >= 0)) {
        open_cell_menu(r, c);
    } else if ((r >= 0) && (gDropRow >= 0)) {   // notes §17: moved, or copied with Alt
        uint8_t  cell   = gView.matrix[r][c];
        uint16_t digits = gView.matDec[r][c];

        one_step_begin();
        set_cell_whole(gDropRow, gDropCol, cell, digits);

        if (!alt_modifier_held()) {
            set_cell(r, c, 0, 0);
        }
        one_step_end();
        gSelRow = gDropRow;
        gSelCol = gDropCol;
    }
    gMenuOnRelease = false;
    gDragRow       = -1;
    gDropRow       = -1;
}

static void matrix_hover(tCoord at) {
    int r = -1, c = -1;

    if (!matrix_cell_at(at, &r, &c)) {
        r = -1;
        c = -1;
    }

    if ((r != gHoverRow) || (c != gHoverCol)) {
        gHoverRow = r;
        gHoverCol = c;
        synthlib_request_redraw();
    }
}

// notes §4: + and - step through the values a cell can hold, skipping the decimal
static uint8_t step_value(uint8_t v, int by) {
    int next = (int)v + by;

    if (next == kHakenMatDec) {
        next += by;
    }
    return (uint8_t)((next < 0) ? 0 : ((next > 60) ? 60 : next));
}

static bool matrix_char(unsigned int cp) {
    if ((gSelRow < 0) || (gSelCol < 0)) {
        return false;
    }

    if (gDecimalEntry) {
        if ((cp >= '0') && (cp <= '9')) {
            size_t n = strlen(gDecimal);

            gDecimal[n]     = (char)cp;
            gDecimal[n + 1] = '\0';

            if ((n + 1) >= DECIMAL_DIGITS) {
                end_decimal(true);
            }
            synthlib_request_redraw();
            return true;
        }
        end_decimal(true);
    }

    if ((cp >= 'a') && (cp <= 'z')) {
        cp = cp - 'a' + 'A';
    }

    if ((cp >= 'A') && (cp <= 'V')) {
        set_cell(gSelRow, gSelCol, (uint8_t)(cp - 'A' + 1), 0);
        gPrimeRow = gSelRow;
        gPrimeCol = gSelCol;
        gFormula  = cp - 'A' + 1;
        return true;
    }

    if ((cp == '\'') && (gPrimeRow == gSelRow) && (gPrimeCol == gSelCol) && (cell_value(gSelRow, gSelCol) <= 22)) {
        set_cell(gSelRow, gSelCol, (uint8_t)(cell_value(gSelRow, gSelCol) + 22), 0);
        gFormula  = cell_value(gSelRow, gSelCol);
        gPrimeRow = -1;
        return true;
    }
    gPrimeRow = -1;

    if ((cp >= 'W') && (cp <= 'Z')) {
        set_cell(gSelRow, gSelCol, (uint8_t)(45 + (cp - 'W')), 0);
        return true;
    }

    if ((cp >= '1') && (cp <= '9')) {
        set_cell(gSelRow, gSelCol, (uint8_t)(49 + (cp - '0')), 0);
        return true;
    }

    if (cp == '.') {
        gDecimalEntry = true;
        gDecimal[0]   = '\0';
        synthlib_request_redraw();
        return true;
    }

    if (cp == ' ') {
        toggle_mute(gSelRow, gSelCol);
        return true;
    }

    if ((cp == '+') || (cp == '=') || (cp == '-')) {
        set_cell(gSelRow, gSelCol, step_value(cell_value(gSelRow, gSelCol), (cp == '-') ? -1 : 1), 0);
        return true;
    }
    return false;
}

static bool matrix_key(int key) {
    if ((gSelRow < 0) || (gSelCol < 0)) {
        return false;
    }

    switch (key) {
        case GLFW_KEY_ESCAPE:

            if (gDecimalEntry) {
                end_decimal(false);
            } else {
                gSelRow = -1;
                gSelCol = -1;
            }
            break;

        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            end_decimal(true);
            break;

        case GLFW_KEY_BACKSPACE:
        case GLFW_KEY_DELETE:

            if (gDecimalEntry && (gDecimal[0] != '\0')) {
                gDecimal[strlen(gDecimal) - 1] = '\0';
            } else {
                end_decimal(false);
                set_cell(gSelRow, gSelCol, 0, 0);
            }
            break;

        case GLFW_KEY_LEFT:
        case GLFW_KEY_RIGHT:
            end_decimal(true);

            do {
                gSelCol = (gSelCol + ((key == GLFW_KEY_LEFT) ? (HAKEN_COLUMNS - 1) : 1)) % HAKEN_COLUMNS;
            } while (gColX[gSelCol] < 0.0);

            break;

        case GLFW_KEY_UP:
        case GLFW_KEY_DOWN:
            end_decimal(true);

            do {
                gSelRow = (gSelRow + ((key == GLFW_KEY_UP) ? (HAKEN_ROWS - 1) : 1)) % HAKEN_ROWS;
            } while (gRowY[gSelRow] < 0.0);

            break;

        default:
            return false;
    }
    gPrimeRow = -1;
    synthlib_request_redraw();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// The formula page (notes §7)

typedef enum {
    eFieldList = 0,
    eFieldNumber,   // 0..hi
    eFieldSigned,   // a magnitude 0..hi with a sign flag, shown /100
    eFieldNote,     // a note number
} tFieldKind;

typedef enum {
    eBoxW = 0,
    eBoxX,
    eBoxY,
    eBoxZ,
    eBoxMore,
    eBoxMore2,
    eBoxes
} tBox;

typedef struct {
    const char *         label;
    tBox                 box;
    tFieldKind           kind;
    uint8_t              id, id2;         // id2: the secondary value (blend), 0 for none
    int                  neg, neg2;       // the sign flags, -1 for none
    const char *const *  names;           // a list's names by value
    const char *const ** namesRef;        // or a list built at start
    int                  count;           // list length, or a number's top
    bool (*shown)(const uint8_t * f);
} tField;

static bool w_is_sg(const uint8_t * f) {
    return (f[40] >= 2) && (f[40] <= 11);
}

static bool w_is_tap(const uint8_t * f) {
    return f[40] == 12;
}

static bool w_has_macro(const uint8_t * f) {
    return (f[66] == 1) || (f[66] == 2);
}

static bool blend_by_formula(const uint8_t * f) {
    return f[39] == 2;
}

static bool blend_by_macro(const uint8_t * f) {
    return f[39] == 3;
}

static bool blend_on(const uint8_t * f) {
    return f[39] != 0;
}

static const char *const * gSgWRef    = gSgWNames;
static const char *const * gShapeRef  = gShapeNames;
static const char *const * gSgMRef    = gSgMNames;
static const char *const * gMacroRef  = gMacroNames;
static const char *const * gMacro0Ref = gMacroOrNoneNames;
static const char *const * gAncValRef = gAncValNames;
static const char *const * gFormRef   = gFormulaOrNoneNames;

static const tField        kFields[]  = {
    {"Source",        eBoxW,     eFieldList,    40,  0, -1, -1, NULL,       &gSgWRef,     14, NULL            },
    {"Shape",         eBoxW,     eFieldList,    50,  0, -1, -1, NULL,       &gShapeRef,   57, w_is_sg         },
    {"Tap",           eBoxW,     eFieldList,    50,  0, -1, -1, kTaps,      NULL,          4, w_is_tap        },
    {"Phase",         eBoxW,     eFieldList,   117,  0, -1, -1, NULL,       &gSgMRef,     48, w_is_sg         },
    {"Height",        eBoxW,     eFieldSigned,  42, 73, 13, 14, NULL,       NULL,        127, NULL            },
    {"Multiply",      eBoxW,     eFieldList,    41,  0, -1, -1, kMult,      NULL,          8, NULL            },
    {"Scale",         eBoxW,     eFieldList,    66,  0, -1, -1, kScaleW,    NULL,          7, NULL            },
    {"Macro",         eBoxW,     eFieldList,    67,  0, -1, -1, NULL,       &gMacroRef,   96, w_has_macro     },
    {"Low note",      eBoxW,     eFieldNote,   118,  0, -1, -1, NULL,       NULL,        127, NULL            },
    {"High note",     eBoxW,     eFieldNote,   119,  0, -1, -1, NULL,       NULL,        127, NULL            },
    {"Every octave",  eBoxW,     eFieldList,   124,  0, -1, -1, kOnOff,     NULL,          2, NULL            },
    {"From start",    eBoxW,     eFieldList,   125,  0, -1, -1, kOnOff,     NULL,          2, NULL            },

    {"Input",         eBoxX,     eFieldList,     4,  0, -1, -1, kInitX,     NULL,          8, NULL            },
    {"Curve",         eBoxX,     eFieldList,    85,  0, -1, -1, kTransX,    NULL,         12, NULL            },
    {"Multiply",      eBoxX,     eFieldList,     1,  0, -1, -1, kMult,      NULL,          8, NULL            },
    {"Macro",         eBoxX,     eFieldList,    27,  0, -1, -1, NULL,       &gMacro0Ref,  91, NULL            },
    {"Zero at",       eBoxX,     eFieldNote,    44,  0, -1, -1, NULL,       NULL,        127, NULL            },
    {"Quantize",      eBoxX,     eFieldList,   112,  0, -1, -1, kQuant,     NULL,         12, NULL            },

    {"Input",         eBoxY,     eFieldList,     5,  0, -1, -1, kInitY,     NULL,          4, NULL            },
    {"Curve",         eBoxY,     eFieldList,    55,  0, -1, -1, kTransYZ,   NULL,         10, NULL            },
    {"Multiply",      eBoxY,     eFieldList,     2,  0, -1, -1, kMult,      NULL,          8, NULL            },
    {"Macro",         eBoxY,     eFieldList,    28,  0, -1, -1, NULL,       &gMacro0Ref,  91, NULL            },

    {"Input",         eBoxZ,     eFieldList,     6,  0, -1, -1, kInitZ,     NULL,          5, NULL            },
    {"Curve",         eBoxZ,     eFieldList,    62,  0, -1, -1, kTransYZ,   NULL,         10, NULL            },
    {"Multiply",      eBoxZ,     eFieldList,     3,  0, -1, -1, kMult,      NULL,          8, NULL            },
    {"Macro",         eBoxZ,     eFieldList,    29,  0, -1, -1, NULL,       &gMacro0Ref,  91, NULL            },

    {"Operator",      eBoxMore,  eFieldList,    38,  0, -1, -1, kOp,        NULL,          5, NULL            },
    {"Ancillary 1",   eBoxMore,  eFieldList,    56,  0, -1, -1, kAncOp,     NULL,         13, NULL            },
    {"  by",          eBoxMore,  eFieldList,    57,  0, -1, -1, NULL,       &gAncValRef, 127, NULL            },
    {"Ancillary 2",   eBoxMore,  eFieldList,   100,  0, -1, -1, kAncOp,     NULL,         13, NULL            },
    {"  by",          eBoxMore,  eFieldList,   101,  0, -1, -1, NULL,       &gAncValRef, 127, NULL            },
    {"Applies to",    eBoxMore,  eFieldList,     7,  0, -1, -1, kAncDom,    NULL,          5, NULL            },
    {"Lookup",        eBoxMore,  eFieldList,     8,  0, -1, -1, kAncLookup, NULL,          7, NULL            },
    {"kHz to note",   eBoxMore,  eFieldList,    10,  0, -1, -1, kOnOff,     NULL,          2, NULL            },
    {"Col. limiter",  eBoxMore,  eFieldList,     9,  0, -1, -1, kOnOff,     NULL,          2, NULL            },
    {"Touch area",    eBoxMore,  eFieldList,    11,  0, -1, -1, kOnOff,     NULL,          2, NULL            },

    {"Interpolation", eBoxMore2, eFieldNumber,  48, 82, -1, -1, NULL,       NULL,        100, NULL            },
    {"Persistence",   eBoxMore2, eFieldNumber,  63, 81, -1, -1, NULL,       NULL,        100, NULL            },
    {"Reluctance",    eBoxMore2, eFieldNumber,  96, 97, -1, -1, NULL,       NULL,        100, NULL            },
    {"Blend",         eBoxMore2, eFieldList,    39,  0, -1, -1, kBlend,     NULL,          9, NULL            },
    {"  formula",     eBoxMore2, eFieldList,    68,  0, -1, -1, NULL,       &gFormRef,    45, blend_by_formula},
    {"  macro",       eBoxMore2, eFieldList,    68,  0, -1, -1, NULL,       &gMacroRef,   96, blend_by_macro  },
    {"  curve",       eBoxMore2, eFieldList,    12,  0, -1, -1, kTransYZ,   NULL,         10, blend_on        },
    {"  from",        eBoxMore2, eFieldNumber, 121,  0, -1, -1, NULL,       NULL,         12, blend_on        },
    {"  to",          eBoxMore2, eFieldNumber, 123,  0, -1, -1, NULL,       NULL,         12, blend_on        },
};
#define FIELDS    (sizeof(kFields) / sizeof(kFields[0]))

typedef struct {
    uint8_t hBeg, hEnd, vBeg, vEnd;       // ids
    int     negBeg, negEnd;
    uint8_t vBeg2, vEnd2;
    int     negBeg2, negEnd2;
    uint8_t trans;
    bool    transIsX;
} tShelf;

static const tShelf        kShelf[3]  = {
    {43, 49, 45, 46, 15, 17, 75, 76, 16, 18, 85, true },
    {53, 54, 51, 52, 19, 21, 77, 78, 20, 22, 55, false},
    {60, 61, 58, 59, 23, 25, 79, 80, 24, 26, 62, false},
};

static tRectangle          gFieldRect[FIELDS];
static bool                gFieldShown[FIELDS];
static tRectangle          gShelfRect[3];
static tRectangle          gSecondaryButton;
static tRectangle          gCopyButton;
static int                 gGrabField = -1;
static int                 gGrabShelf = -1;
static int                 gGrabPoint = -1; // 0 the left end, 1 the right end
static double              gGrabStartY;
static int                 gGrabStartValue;

static const uint8_t * formula_values(void) {
    return gView.formula[gFormula];
}

static uint8_t field_id(const tField * fd) {
    return (gSecondary && (fd->id2 != 0)) ? fd->id2 : fd->id;
}

static int field_neg(const tField * fd) {
    return (gSecondary && (fd->neg2 >= 0)) ? fd->neg2 : fd->neg;
}

static int signed_value(uint8_t id, int neg) {   // notes §7: with its flag, 0 is -1.00
    const uint8_t * f = formula_values();
    int             v = f[id];

    return ((neg >= 0) && f[neg]) ? (v - 100) : v;
}

static void note_name(int n, char * out, size_t size) {
    static const char *const kNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

    snprintf(out, size, "%d  %s%d", n, kNames[n % 12], (n / 12) - 1);
}

static void field_text(const tField * fd, char * out, size_t size) {
    const uint8_t *     f     = formula_values();
    uint8_t             id    = field_id(fd);
    int                 v     = f[id];
    const char *const * names = (fd->namesRef != NULL) ? *fd->namesRef : fd->names;

    switch (fd->kind) {
        case eFieldList:
            snprintf(out, size, "%s", ((v < fd->count) && (names != NULL)) ? names[v] : "?");
            break;

        case eFieldSigned:
            snprintf(out, size, "%.2f", signed_value(id, field_neg(fd)) / 100.0);
            break;

        case eFieldNote:
            note_name(v, out, size);
            break;

        default:
            snprintf(out, size, "%d", v);
            break;
    }
}

static void field_set(const tField * fd, int value) {
    uint8_t id  = field_id(fd);
    int     neg = field_neg(fd);

    if (fd->kind == eFieldSigned) {
        value = (value < -100) ? -100 : ((value > fd->count) ? fd->count : value);
        poke_formula(id, (uint8_t)((value < 0) ? (value + 100) : value), neg, value < 0);
    } else {
        int top = (fd->kind == eFieldList) ? (fd->count - 1) : fd->count;

        value = (value < 0) ? 0 : ((value > top) ? top : value);
        poke_formula(id, (uint8_t)value, -1, false);
    }
}

static int gMenuField;

static void pick_field(uint32_t value) {
    gFormSelSent = false;
    field_set(&kFields[gMenuField], (int)value);
}

// The transfer curve between the shelves, as a picture: t 0..1 to 0..1
static double curve(uint8_t trans, bool isX, double t) {
    int c = isX ? ((trans >= 2) ? (trans - 2) : 0) : trans;   // X's Octaves and kHz draw as straight lines

    switch (c) {
        case 1:  return t * t * (3.0 - (2.0 * t));                                         // gentle S

        case 2:  return t * t;

        case 3:  return sqrt(t);

        case 4:  return floor(t * 2.0 * 0.9999) / 1.0;                                     // two step

        case 5:  return floor(t * 3.0 * 0.9999) / 2.0;                                     // three step

        case 9:  return 0.5 + (0.5 * tanh(6.0 * (t - 0.5)) / tanh(3.0));                   // steep S

        default: return t;
    }
}

static void shelf_values(int s, int * hBeg, int * hEnd, int * vBeg, int * vEnd) {
    const tShelf *  sh = &kShelf[s];
    const uint8_t * f  = formula_values();

    *hBeg = f[sh->hBeg];
    *hEnd = f[sh->hEnd];
    *vBeg = gSecondary ? signed_value(sh->vBeg2, sh->negBeg2) : signed_value(sh->vBeg, sh->negBeg);
    *vEnd = gSecondary ? signed_value(sh->vEnd2, sh->negEnd2) : signed_value(sh->vEnd, sh->negEnd);
}

#define SHELF_CURVE_POINTS    (12) // between the two ends; SynthLib's graph takes 16 points in all

static double shelf_y(int v) {     // -1.00..1.00 as the graph's 0..1, with room above and below
    return 0.5 + ((v / 100.0) * 0.45);
}

// notes §7: the shelf as SynthLib's breakpoint graph - the two ends movable, the curve fixed points between
static uint32_t shelf_points(int s, tGraphPoint * points) {
    int      hBeg, hEnd, vBeg, vEnd;
    uint32_t n = 0;
    double   a, b;

    shelf_values(s, &hBeg, &hEnd, &vBeg, &vEnd);
    a           = hBeg / 12.0;
    b           = hEnd / 12.0;
    points[n++] = (tGraphPoint){
        0.0, shelf_y(vBeg), false, false
    };
    points[n++] = (tGraphPoint){
        a, shelf_y(vBeg), true, true
    };

    for (int k = 1; k <= SHELF_CURVE_POINTS; k++) {
        double t = k / (SHELF_CURVE_POINTS + 1.0);
        double c = curve(formula_values()[kShelf[s].trans], kShelf[s].transIsX, t);

        points[n++] = (tGraphPoint){
            a + ((b - a) * t), shelf_y(vBeg) + ((shelf_y(vEnd) - shelf_y(vBeg)) * c), false, false
        };
    }

    points[n++] = (tGraphPoint){
        b, shelf_y(vEnd), true, true
    };
    points[n++] = (tGraphPoint){
        1.0, shelf_y(vEnd), false, false
    };
    return n;
}

#define SHELF_LEFT     (1)                          // the movable points' indices
#define SHELF_RIGHT    (SHELF_CURVE_POINTS + 2)

static void draw_shelf(int s, tRectangle r) {
    static const tGraphStyle kStyle = {
        .frame = {0.40, 0.40, 0.43}, .line = {0.95, 0.70, 0.30}, .point = {1.0, 1.0, 1.0}, .activePoint = {0.95, 0.35, 0.25}, .axisY = 0.5,
    };
    tGraphPoint              points[GRAPH_MAX_POINTS];
    uint32_t                 count  = shelf_points(s, points);
    int                      hBeg, hEnd, vBeg, vEnd;
    char                     text[48];

    gShelfRect[s] = r;
    shelf_values(s, &hBeg, &hEnd, &vBeg, &vEnd);
    graph_draw(mainArea, r, points, count, &kStyle, (gGrabShelf == s) ? ((gGrabPoint == 0) ? SHELF_LEFT : SHELF_RIGHT) : -1);
    snprintf(text, sizeof(text), "%.2f  @%d", vBeg / 100.0, hBeg);
    text_at(r.coord.x + 2.0, r.coord.y + r.size.h + 2.0, SMALL_H, kColourDim, text);
    snprintf(text, sizeof(text), "%.2f  @%d", vEnd / 100.0, hEnd);
    text_at(r.coord.x + r.size.w - get_text_width(text, SMALL_H, eNoCache) - 2.0, r.coord.y + r.size.h + 2.0, SMALL_H, kColourDim, text);
}

// notes §9: a value chip is SynthLib's button, as the panel's choices are
static void chip(tRectangle r, const char * text, bool held) {
    double h = fitted_height(text, SMALL_H + 1.0, r.size.w - 6.0);

    draw_button(mainArea, r, "", held ? (tRgb)RGB_ORANGE_2 : (tRgb){0.62, 0.62, 0.64});
    text_at(r.coord.x + DRAW_BUTTON_MARGIN + 2.0, r.coord.y + DRAW_BUTTON_MARGIN + ((r.size.h - h) / 2.0), h, (tRgb)RGB_BLACK, text);
}

static const char *const kBoxName[eBoxes] = {"W", "X", "Y", "Z", "FORMULA", "FORMULA"};

static void draw_field(uint32_t i, double x, double y, double w) {
    const tField * fd  = &kFields[i];
    char           text[48];
    tRectangle     r   = {{x + (w * 0.42), y}, {w * 0.58, 12.0}};
    bool           two = gSecondary && (fd->id2 != 0);

    text_at(x, y + 2.0, SMALL_H, two ? kColourConstant : kColourDim, fd->label);
    field_text(fd, text, sizeof(text));
    chip(r, text, gGrabField == (int)i);
    gFieldRect[i] = draw_button_bounds(r);

    char           name[72];

    snprintf(name, sizeof(name), "%s / %s: %s", kBoxName[fd->box], fd->label + strspn(fd->label, " "), text);
    help_tip((tRectangle){{x, y}, {w, 15.0}}, name, help_field(kBoxName[fd->box], fd->label));
}

static void uses_of_formula(char * out, size_t size) {
    char   row[32], col[64];
    size_t n    = 0;
    int    uses = 0;

    out[0] = '\0';

    for (int r = 0; r < HAKEN_ROWS; r++) {
        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            if (cell_value(r, c) != gFormula) {
                continue;
            }

            if (uses++ < 3) {
                row_label(r, row, sizeof(row));
                column_long_name(c, col, sizeof(col));
                n += (size_t)snprintf(out + n, (n < size) ? (size - n) : 0, "%s%s > %s", (uses > 1) ? ";  " : "", row, col);
            }
        }
    }

    if (uses == 0) {
        snprintf(out, size, "not in the matrix - it is lost when the preset is stored unless a cell uses it");
    } else if (uses > 3) {
        snprintf(out + n, (n < size) ? (size - n) : 0, "  (+%d more)", uses - 3);
    }
}

static void draw_words(double x, double y, double w) {   // the formula shown, in words
    char text[MW_TEXT + 4];

    snprintf(text, sizeof(text), "= ");
    mw_formula_words(&gWords, (int)gFormula, text + 2, sizeof(text) - 2);
    text_at(x, y, fitted_height(text, TEXT_H, w), kColourConstant, text);
}

static void draw_formula_page(tRectangle area) {
    char            text[256], name[8];
    double          editW = area.size.w - LIST_W - 12.0;
    double          boxW  = (editW - 3.0 * 8.0) / 5.0;
    double          top   = area.coord.y;
    const uint8_t * f     = formula_values();

    (void)in_words();
    draw_undo(area);
    draw_formula_list((tRectangle){{area.coord.x + area.size.w - LIST_W, top}, {LIST_W, area.size.h}}, true);
    formula_name(gFormula, name, sizeof(name));
    snprintf(text, sizeof(text), "Formula %s", name);
    text_at(area.coord.x, top, 16.0, kColourFormula, text);
    uses_of_formula(text, sizeof(text));
    text_at(area.coord.x + 110.0, top + 5.0, SMALL_H + 1.0, kColourDim, text);

    for (uint32_t i = 0; i < FIELDS; i++) {
        gFieldShown[i] = false;
    }

    if (!gView.formulaRead[gFormula]) {
        text_at(area.coord.x, top + 30.0, TEXT_H, kColourHeading, gHaveView ? "Reading the formula from the instrument..." : "Waiting for the instrument...");
        return;
    }
    // the operator, written out between the boxes
    snprintf(text, sizeof(text), "%s = %s", name, (f[38] < 5) ? kOp[f[38]] : "?");
    text_at(area.coord.x, top + 22.0, TEXT_H + 1.0, kColourText, text);

    gSecondaryButton = (tRectangle){{
                                        area.coord.x + 260.0, top + 20.0
                                    }, {
                                        120.0, 14.0
                                    }
    };
    draw_button(mainArea, gSecondaryButton, "", gSecondary ? kColourConstant : (tRgb)RGB_GREY_7);
    text_centred(gSecondaryButton, SMALL_H + 1.0, (tRgb)RGB_BLACK, gSecondary ? "Editing SECONDARY" : "Editing PRIMARY");
    gSecondaryButton = draw_button_bounds(gSecondaryButton);
    help_tip(gSecondaryButton, gSecondary ? "Editing SECONDARY" : "Editing PRIMARY", help_button("Editing PRIMARY"));
    gCopyButton      = (tRectangle){{
                                        area.coord.x + 390.0, top + 20.0
                                    }, {
                                        120.0, 14.0
                                    }
    };
    draw_button(mainArea, gCopyButton, "", (tRgb)RGB_GREY_7);
    text_centred(gCopyButton, SMALL_H + 1.0, (tRgb)RGB_BLACK, "Copy formula from...");
    gCopyButton      = draw_button_bounds(gCopyButton);
    help_tip(gCopyButton, "Copy formula from...", help_button("Copy formula from..."));
    draw_watch(area.coord.x + 524.0, top + 20.0);
    draw_words(area.coord.x + 650.0, top + 22.0, editW - 650.0);

    double boxTop = top + 44.0;

    for (int b = 0; b < 4; b++) {
        double x = area.coord.x + (b * (boxW + 8.0));
        double y = boxTop + 14.0;

        text_at(x, boxTop, TEXT_H + 2.0, kColourHeading, (const char *[]){"W", "X  (pitch)", "Y  (aftertouch)", "Z  (depth)"}
                [b]);

        if (b > 0) {
            draw_shelf(b - 1, (tRectangle){{x, y}, {boxW, 70.0}});
            help_tip((tRectangle){{x, y}, {boxW, 70.0}}, kBoxName[b], help_field(kBoxName[b], "Shelves"));
            y += 84.0;
        }

        for (uint32_t i = 0; i < FIELDS; i++) {
            if ((kFields[i].box == (tBox)b) && ((kFields[i].shown == NULL) || kFields[i].shown(f))) {
                draw_field(i, x, y, boxW);
                gFieldShown[i] = true;
                y             += 15.0;
            }
        }
    }

    for (int b = 4; b < 6; b++) {   // the rest of the formula, in one column
        double x = area.coord.x + (4 * (boxW + 8.0));
        double y = boxTop + 14.0 + ((b == 5) ? (10.0 * 15.0 + 8.0) : 0.0);

        if (b == 4) {
            text_at(x, boxTop, TEXT_H + 2.0, kColourHeading, "Formula");
        }

        for (uint32_t i = 0; i < FIELDS; i++) {
            if ((kFields[i].box == (tBox)b) && ((kFields[i].shown == NULL) || kFields[i].shown(f))) {
                draw_field(i, x, y, boxW);
                gFieldShown[i] = true;
                y             += 15.0;
            }
        }
    }

    text_at(area.coord.x, area.coord.y + area.size.h - 12.0, SMALL_H, kColourDim,
            "Drag the shelf ends; click a list, drag a number (shift for fine). Blue labels follow PRIMARY / SECONDARY.");
}

static void pick_copy_from(uint32_t value) {
    tHakenMessage m;

    before_edit();
    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcFormSel, (uint8_t)gFormula);
    haken_cc(&m, kHakenCh16, 35, (uint8_t)value);   // ccFormCopy: 0 copies primary to secondary
    send(&m);
    gEditedAt[gFormula]    = now_s();
    gReadBackDue[gFormula] = true;
}

static void open_copy_menu(void) {
    static char         names[45][NAME_LEN];
    static const char * byValue[45];

    byValue[0] = "Primary to secondary";   // longer than NAME_LEN

    for (uint32_t f = 1; f < 45; f++) {
        formula_name(f, names[f], NAME_LEN);
        byValue[f] = (f == gFormula) ? "" : names[f];
    }

    open_menu((tCoord){gCopyButton.coord.x, gCopyButton.coord.y + gCopyButton.size.h}, byValue, NULL, 45, -1, pick_copy_from);
}

static bool formula_press(tCoord at) {
    if (button_press(at)) {
        return true;
    }
    int f = formula_list_hit(at);

    if (f > 0) {
        gFormula = (uint32_t)f;

        if (!gView.formulaRead[f]) {
            haken_midi_request_formula((uint8_t)f);
        }
        synthlib_request_redraw();
        return true;
    }

    if (!gView.formulaRead[gFormula]) {
        return false;
    }

    if (within_rectangle(at, gSecondaryButton)) {
        gSecondary = !gSecondary;
        synthlib_request_redraw();
        return true;
    }

    if (within_rectangle(at, gCopyButton)) {
        open_copy_menu();
        return true;
    }

    for (int s = 0; s < 3; s++) {   // a shelf end
        tGraphPoint points[GRAPH_MAX_POINTS];
        uint32_t    count = shelf_points(s, points);
        int32_t     hit   = graph_hit_point(gShelfRect[s], points, count, at);

        if (hit >= 0) {
            gGrabShelf   = s;
            gGrabPoint   = (hit == SHELF_LEFT) ? 0 : 1;
            gFormSelSent = false;
            return true;
        }
    }

    for (uint32_t i = 0; i < FIELDS; i++) {
        if (!gFieldShown[i] || !within_rectangle(at, gFieldRect[i])) {
            continue;
        }
        const tField * fd = &kFields[i];

        if (fd->kind == eFieldList) {
            const char *const * names = (fd->namesRef != NULL) ? *fd->namesRef : fd->names;

            gMenuField   = (int)i;
            gFormSelSent = false;
            open_menu((tCoord){gFieldRect[i].coord.x, gFieldRect[i].coord.y + gFieldRect[i].size.h}, names, NULL, (uint32_t)fd->count,
                      formula_values()[field_id(fd)], pick_field);
            return true;
        }
        gGrabField      = (int)i;
        gGrabStartY     = at.y;
        gGrabStartValue = (fd->kind == eFieldSigned) ? signed_value(field_id(fd), field_neg(fd)) : formula_values()[field_id(fd)];
        gFormSelSent    = false;
        return true;
    }

    return false;
}

static void formula_drag(tCoord at) {
    if (gGrabField >= 0) {
        const tField * fd    = &kFields[gGrabField];
        double         px    = shift_modifier_held() ? (DRAG_STEP_PX * 3.0) : DRAG_STEP_PX;
        int            value = gGrabStartValue + (int)lround((gGrabStartY - at.y) / px);
        int            lo    = (fd->kind == eFieldSigned) ? -100 : 0;

        value = (value < lo) ? lo : ((value > fd->count) ? fd->count : value);

        int            now   = (fd->kind == eFieldSigned) ? signed_value(field_id(fd), field_neg(fd)) : formula_values()[field_id(fd)];

        if (value != now) {
            field_set(fd, value);
        }
        return;
    }

    if (gGrabShelf >= 0) {   // notes §7: the left end moves HBeg and VBeg, the right end HEnd and VEnd
        const tShelf * sh = &kShelf[gGrabShelf];
        tRectangle     r  = gShelfRect[gGrabShelf];
        int            hBeg, hEnd, vBeg, vEnd;
        tCoord         g  = graph_position(r, at);
        int            h  = (int)lround(g.x * 12.0);
        int            v  = (int)lround(((g.y - 0.5) / 0.45) * 100.0);

        shelf_values(gGrabShelf, &hBeg, &hEnd, &vBeg, &vEnd);
        h = (h < 0) ? 0 : ((h > 12) ? 12 : h);
        v = (v < -100) ? -100 : ((v > 100) ? 100 : v);

        if (gGrabPoint == 0) {
            h = (h > hEnd) ? hEnd : h;

            if (h != hBeg) {
                poke_formula(sh->hBeg, (uint8_t)h, -1, false);
            }

            if (v != vBeg) {
                poke_formula(gSecondary ? sh->vBeg2 : sh->vBeg, (uint8_t)((v < 0) ? (v + 100) : v), gSecondary ? sh->negBeg2 : sh->negBeg, v < 0);
            }
        } else {
            h = (h < hBeg) ? hBeg : h;

            if (h != hEnd) {
                poke_formula(sh->hEnd, (uint8_t)h, -1, false);
            }

            if (v != vEnd) {
                poke_formula(gSecondary ? sh->vEnd2 : sh->vEnd, (uint8_t)((v < 0) ? (v + 100) : v), gSecondary ? sh->negEnd2 : sh->negEnd, v < 0);
            }
        }
    }
}

static void formula_release(tCoord at) {
    (void)button_release(at);
    gGrabField   = -1;
    gGrabShelf   = -1;
    gGrabPoint   = -1;
    gFormSelSent = false;
}

static bool formula_char(unsigned int cp) {   // a letter picks a formula
    if ((cp >= 'a') && (cp <= 'v')) {
        gFormula = cp - 'a' + 1;
    } else if ((cp >= 'A') && (cp <= 'V')) {
        gFormula = cp - 'A' + 23;
    } else {
        return false;
    }

    if (!gView.formulaRead[gFormula]) {
        haken_midi_request_formula((uint8_t)gFormula);
    }
    synthlib_request_redraw();
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// The CONNECTIONS page: connections.c over this sound (notes §11)

static void conn_apply(const tMwEdit * edits, int count, const char * label) {
    (void)label;
    one_step_begin();

    for (int i = 0; i < count; i++) {
        const tMwEdit * e = &edits[i];

        if (e->kind == eMwCell) {
            set_cell_whole(e->a, e->b, e->value, e->digits);
        } else if (e->kind == eMwSetting) {
            set_mat_poke(e->b, e->value);
        } else {
            write_formula(e->a, e->record);
        }
    }

    one_step_end();
}

static void conn_type(int block, tRectangle under) {
    tCoord to = {under.coord.x, under.coord.y + under.size.h};

    if (block < 5) {
        gMenuIndex = block + 1;
        open_menu(to, kOscFilType, NULL, OSCFIL_TYPES, oscfil_type(block + 1), pick_oscfil_type);
    } else if (block < 8) {
        int bank = block - 5;

        gMenuIndex = bank;
        open_menu(to, (bank == 2) ? kBankCType : kBankType, (bank == 0) ? kBankAValues : ((bank == 1) ? kBankBValues : kBankCValues),
                  (bank == 0) ? sizeof(kBankAValues) : ((bank == 1) ? sizeof(kBankBValues) : sizeof(kBankCValues)), gView.matPoke[kHakenMatPokeBankA + bank], pick_bank_type);
    } else if (block < 13) {
        gMenuIndex = block - 7;
        open_menu(to, kSgType, NULL, 4, gView.matPoke[HAKEN_MAT_POKE_SG_TYPE(block - 7)] & 3, pick_sg_type);
    } else {
        gMenuIndex = (block == 14) ? 106 : 107;
        open_menu(to, (block == 14) ? kRowTyp1 : kRowTyp2, NULL, (block == 14) ? 3 : 5, gView.matPoke[gMenuIndex], pick_row_type);
    }
}

static void                   (*gConnPick)(int index);

static void conn_picked(uint32_t value) {
    gConnPick((int)value);
}

static void conn_menu(tRectangle under, const char *const * names, int count, void (*pick)(int index)) {
    gConnPick = pick;
    open_long_menu(under, names, (uint32_t)count, conn_picked);
}

static const tConnectionsHost kConnections = {in_words, conn_apply, open_formula, conn_type, conn_menu};

static void draw_connections(tRectangle area) {
    draw_undo(area);

    if (gHaveView) {
        area.size.h -= 8.0;
        connections_draw(area);
    } else {
        text_at(area.coord.x, area.coord.y, TEXT_H, kColourHeading, "Waiting for the instrument's configuration...");
    }
}

static bool connections_page_press(tCoord at) {
    return button_press(at) || (gHaveView && connections_press(at));
}

static void connections_page_release(tCoord at) {
    if (!button_release(at)) {
        connections_release(at);
    }
}

tPanelPage     kHakenEditorPages[HAKEN_PAGES] = {
    {"CONNECTIONS", NULL, 0, draw_connections,  connections_page_press, connections_drag, connections_page_release, NULL        },
    {"MATRIX",      NULL, 0, draw_matrix,       matrix_press,           matrix_drag,      matrix_release,           matrix_hover},
    {"FORMULAS",    NULL, 0, draw_formula_page, formula_press,          formula_drag,     formula_release,          NULL        },
};
const uint32_t kHakenEditorPageCount          = HAKEN_PAGES;

void haken_editor_init(void) {
    build_names();
    connections_init(&kConnections);
    haken_pages_init(kHakenEditorPages);
    haken_graphs_init(&kHakenEditorPages[PAGE_GRAPHS]);
    haken_presets_init(&kHakenEditorPages[PAGE_PRESETS]);
}

bool haken_editor_key(int key, int mods, int action) {
    if (!on_screen() || ((action != GLFW_PRESS) && (action != GLFW_REPEAT))) {
        return false;
    }

    if ((panel_page() == PAGE_PRESETS) && haken_presets_key(key, mods)) {   // a name being typed
        return true;
    }

    if (mods & (GLFW_MOD_SUPER | GLFW_MOD_CONTROL)) {
        if (key == GLFW_KEY_Z) {
            ((mods & GLFW_MOD_SHIFT) ? haken_editor_redo : haken_editor_undo)();
        }
        return key == GLFW_KEY_Z;
    }

    if (panel_page() == PAGE_MATRIX) {
        return matrix_key(key);
    }
    return false;
}

bool haken_editor_char(unsigned int codepoint) {
    if (!on_screen()) {
        return false;
    }

    if (panel_page() == PAGE_MATRIX) {
        return matrix_char(codepoint);
    }

    if (panel_page() == PAGE_FORMULAS) {
        return formula_char(codepoint);
    }

    if (panel_page() == PAGE_PRESETS) {
        return haken_presets_char(codepoint);
    }
    return false;
}
