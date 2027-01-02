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
// Notes: Docs/code-notes/matrixWords.c.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "matrixWords.h"
#include "templateParts.h"

#define COUNT(a)    ((int)(sizeof(a) / sizeof((a)[0])))

// ---- The parts of a sound and their inputs -----------------------------------------------------------------------------------

static const tMwBlock    kBlocks[MW_BLOCKS] = {
    {12, 14,  1,  1}, {15, 17,  2,  2}, {18, 20,  3,  3}, {21, 23,  4,  4}, {24, 26,  5,  5},
    {27, 34,  6,  6}, {35, 42,  7,  7}, {43, 50,  8,  8},
    {51, 52, -1, -1}, {53, 54, -1, -1}, {55, 56, -1, -1}, {57, 58, -1, -1}, {59, 60, -1, -1},
    {-1, -1,  0,  0}, {-1, -1,  9, 10},
    { 0,  1, -1, -1}, { 2,  3, -1, -1}, { 4,  5, -1, -1}, { 6,  7, -1, -1}, { 8, 10, -1, -1},{-1, -1, 11, 12},
};
enum {
    kBlockBankA  = 5,
    kBlockBankC  = 7,
    kBlockSg1    = 8,
    kBlockNoise  = 13,
    kBlockAudio  = 14,
    kBlockMaster = 15,
    kBlockConv1  = 16,
    kBlockRecirc = 17,
    kBlockConv2  = 18,
    kBlockDry    = 19,
    kBlockSubmix = 20
};

static const char *const kOscFil[]         = {
    "DSF",       "Int DSF",    "Jenny",     "Phase",     "Seeded noise", "Low pass", "High pass", "Band pass", "Notch", "All pass",
    "Low shelf", "High shelf", "LP 1-pole", "HP 1-pole", "Multiplier",   "Tanh",     "BitCrush",  "Shift",     "PWM",   "Ladder",
};
static const char *const kBank[]           = {
    "BiqBank", "BiqGraph", "BiqMouth", "SineBank", "SineSpray", "WaveBank", "HarMan", "ModMan", "CVC", "Kinetic", "Additive",
};
static const char *const kBankC[]          = {
    "VoiceDelay", "SummedDelay", "MicroDelay", "FormulaDelay", "SineSpray", "WaveBank", "HarMan", "", "CVC",
};

#define NOT_USED    {"-", "not used", "", eMwUnused}
#define SOUND_IN(name)     {"In", name, "", eMwSound}
#define KHZ(s, name)       {s, name, "kHz", eMwKhz}
#define AMOUNT(s, name)    {s, name, "", eMwAmount}

static const tMwInput    kOscFilInput[][3] = {        // by type
    { {"PM", "phase modulation", "", eMwSound  }, KHZ("F",    "pitch"), AMOUNT("S", "harmonics")},
    { {"PM", "phase modulation", "", eMwSound  }, KHZ("F",    "pitch"), AMOUNT("S", "harmonics")},
    {AMOUNT("Bx", "decay speed"), AMOUNT("Fx", "pitch, times the master's"), AMOUNT("S", "harmonics")},
    { {"PM", "phase modulation", "", eMwSound  }, KHZ("F",    "pitch"), {"Sp",      "spread", "Hz", eMwHz}},
    {AMOUNT("Sd", "seed"), NOT_USED,{"T",  "new seed",         "", eMwTrigger}},
    {SOUND_IN("sound in"), KHZ("F", "cutoff"), AMOUNT("B", "width")},
    {SOUND_IN("sound in"), KHZ("F", "cutoff"), AMOUNT("B", "width")},
    {SOUND_IN("sound in"), KHZ("F", "centre"), AMOUNT("B", "width")},
    {SOUND_IN("sound in"), KHZ("F", "centre"), AMOUNT("B", "width")},
    {SOUND_IN("sound in"), KHZ("F", "centre"), AMOUNT("B", "width")},
    {SOUND_IN("sound in"), KHZ("F", "corner"), AMOUNT("B", "shelf")},
    {SOUND_IN("sound in"), KHZ("F", "corner"), AMOUNT("B", "shelf")},
    {SOUND_IN("sound in"), KHZ("F", "cutoff"), AMOUNT("T", "micro delay tap")},
    {SOUND_IN("sound in"), KHZ("F", "cutoff"), NOT_USED},
    {SOUND_IN("first sound"),{"In", "second sound",     "", eMwSound  }, AMOUNT("D", "delay of the second")},
    {SOUND_IN("sound in"), AMOUNT("Dr", "drive"), AMOUNT("Mk", "makeup")},
    {SOUND_IN("sound in"), NOT_USED, AMOUNT("Q", "crush")},
    {AMOUNT("Fx", "pitch, times"), KHZ("F", "the sound's own pitch"), KHZ("G", "grains")},
    {AMOUNT("Tr", "towards triangle"), KHZ("F", "pitch"), AMOUNT("PW", "pulse width")},
    {SOUND_IN("sound in"), KHZ("F", "cutoff"), AMOUNT("B", "width, 0 rings")},
};

static const tMwInput    kBankInput[][8]  = {         // by Bank A and B's type; BiqBank's and SineBank's 3 to 8 are chosen, notes §6
    {SOUND_IN("sound in"), KHZ("F",            "pitch"),       NOT_USED,     NOT_USED,           NOT_USED,           NOT_USED,          NOT_USED,               NOT_USED      },
    {SOUND_IN("sound in"), KHZ("F",            "pitch"),       AMOUNT("sF",  "spacing"),         AMOUNT("B",         "width"),          AMOUNT("sB",            "width spread"), AMOUNT("1x", "graph 1"), AMOUNT("2x", "graph 2"), NOT_USED},
    {SOUND_IN("sound in"), AMOUNT("Sh",        "mouth shape"), AMOUNT("sF",  "formants, times"), AMOUNT("oF",        "formants, plus"), AMOUNT("sB",            "width spread"), AMOUNT("C", "centre"), AMOUNT("sA", "level spread"), NOT_USED},
    {{"PM",                "phase modulation", "",             eMwSound},    KHZ("F",            "pitch"),           NOT_USED,          NOT_USED,               NOT_USED, NOT_USED, NOT_USED, NOT_USED},
    {AMOUNT("A",           "level"),           KHZ("F",        "pitch"),     KHZ("H",            "harmonics up to"), AMOUNT("P",        "phase"),               KHZ("S", "sine pitch"), NOT_USED, NOT_USED, NOT_USED},
    {AMOUNT("A",           "level"),           KHZ("F1",       "pitch 1"),   KHZ("F2",           "pitch 2"),         KHZ("F3",          "pitch 3"),             KHZ("F4", "pitch 4"), KHZ("F5", "pitch 5"), AMOUNT("D", "duty"), AMOUNT("W", "even or odd")},
    {AMOUNT("A",           "level"),           KHZ("F",        "pitch"),     KHZ("H",            "harmonics up to"), AMOUNT("I",        "place in the sample"), AMOUNT("S", "spectrum stretch"), NOT_USED, NOT_USED, NOT_USED},
    {SOUND_IN("sound in"), KHZ("F",            "pitch"),       NOT_USED,     NOT_USED,           NOT_USED,           NOT_USED,          NOT_USED,               NOT_USED      },
    {AMOUNT("W1",          "voltage 1"),       AMOUNT("X2",    "voltage 2"), AMOUNT("Y3",        "voltage 3"),       AMOUNT("Z4",       "voltage 4"),           AMOUNT("W5", "voltage 5"), AMOUNT("X6", "voltage 6"), AMOUNT("Y7", "voltage 7"), AMOUNT("Z8", "voltage 8")},
    {{"In",                "push",             "",             eMwSound},    AMOUNT("Bo",        "bow speed"),       AMOUNT("Fr",       "friction"),            KHZ("F", "pitch"), NOT_USED, NOT_USED, NOT_USED, NOT_USED},
    {{"In",                "modulation",       "",             eMwSound},    KHZ("F",            "pitch"),           NOT_USED,          NOT_USED,               NOT_USED, NOT_USED, NOT_USED, NOT_USED},
};
static const tMwInput    kDelayInput[][8] = {         // Bank C's own types
    {SOUND_IN("sound in"),   AMOUNT("D",    "time"),     AMOUNT("T1",            "tap 1"),    AMOUNT("T2",   "tap 2"),               AMOUNT("T3", "tap 3"),    AMOUNT("T4",            "tap 4"),    {"H", "hold", "", eMwTrigger}, NOT_USED},
    {SOUND_IN("sound in"),   AMOUNT("D",    "time"),     AMOUNT("T1",            "tap 1"),    AMOUNT("T2",   "tap 2"),               AMOUNT("T3", "tap 3"),    AMOUNT("T4",            "tap 4"),    {"H", "hold", "", eMwTrigger}, NOT_USED},
    {SOUND_IN("sound in 1"), AMOUNT("T1",   "time 1"),   SOUND_IN("sound in 2"), AMOUNT("T2", "time 2"),     SOUND_IN("sound in 3"), AMOUNT("T3", "time 3"),   SOUND_IN("sound in 4"), AMOUNT("T4", "time 4")},
    {AMOUNT("I1",            "value in 1"), AMOUNT("D1", "time 1"),              AMOUNT("I2", "value in 2"), AMOUNT("D2",            "time 2"),   AMOUNT("I3", "value in 3"),          AMOUNT("D3", "time 3 and 4"), AMOUNT("I4", "value in 4"),{"H", "hold", "", eMwTrigger}},
};
static const tMwInput    kChosen[]        = {         // HakenMidi.h's id_q_ values
    NOT_USED,
    AMOUNT("sF","spacing"),       AMOUNT("qF", "spacing, curved"), AMOUNT("B",  "width"),                AMOUNT("E",  "even or odd"),
    AMOUNT("C", "centre"),        AMOUNT("sB", "width spread"),    AMOUNT("qB", "width spread, curved"), AMOUNT("sA", "level spread"),
    KHZ("1F",   "peak 1 pitch"),  KHZ("2F",    "peak 2 pitch"),    KHZ("3F",    "peak 3 pitch"),
    AMOUNT("1B","peak 1 width"),  AMOUNT("2B", "peak 2 width"),    AMOUNT("3B", "peak 3 width"),
    AMOUNT("1A","peak 1 level"),  AMOUNT("2A", "peak 2 level"),    AMOUNT("3A", "peak 3 level"),
};
static const tMwInput    kKinetic[]       = {         // HakenMidi.h's id_k_ values
    NOT_USED,
    AMOUNT("A","anchor"),    AMOUNT("K", "spring"),        AMOUNT("M", "mass"),   AMOUNT("G", "gravity"),
    AMOUNT("H","height"),    AMOUNT("V", "viscosity"),     AMOUNT("E", "bounce"), AMOUNT("P", "padding"),
    AMOUNT("S","slipping"),  AMOUNT("Q", "quit slipping"),
};
static const tMwInput    kCentre          = AMOUNT("C", "centre");
static const tMwInput    kWidth           = AMOUNT("B", "width");
static const tMwInput    kStretch         = AMOUNT("S", "spectrum stretch");
static const tMwInput    kSpacing[]       = {AMOUNT("sF", "spacing"), AMOUNT("qF", "spacing, curved"), AMOUNT("sA", "level spread")};
static const tMwInput    kWidthSpread[]   = {AMOUNT("sB", "width spread"), AMOUNT("qB", "width spread, curved")};
static const tMwInput    kAdditive2[]     = {
    AMOUNT("I'", "second place"), AMOUNT("dF", "pitch deviation"), AMOUNT("pA", "how many partials"), AMOUNT("N", "noise below")
};
static const tMwInput    kPlace           = AMOUNT("I", "place in the sample");
static const tMwInput    kGraph1[]        = {AMOUNT("1A", "graph 1 on levels"), AMOUNT("1F", "graph 1 on pitches")};
static const tMwInput    kGraph2[]        = {AMOUNT("2A", "graph 2 on levels"), AMOUNT("2B", "graph 2 on widths"), AMOUNT("2T", "graph 2 on decay times")};
static const tMwInput    kDecay           = AMOUNT("T", "decay time");
static const tMwInput    kPluck           = AMOUNT("P", "where it is struck");
static const tMwInput    kWaveDuty[]      = {AMOUNT("oD", "duty offset"), AMOUNT("W", "even or odd")};
static const tMwInput    kPhaseSpread     = AMOUNT("sP", "phase spread");
static const tMwInput    kUnnamed[8]      = {         // a column whose use depends on a choice this does not hold
    AMOUNT("1", "column 1"), AMOUNT("2", "column 2"), AMOUNT("3", "column 3"), AMOUNT("4", "column 4"),
    AMOUNT("5", "column 5"), AMOUNT("6", "column 6"), AMOUNT("7", "column 7"), AMOUNT("8", "column 8"),
};
static const tMwInput    kSgInput[][2]    = {
    {{"F", "speed", "Hz", eMwHz   }, {"T",  "start",        "",   eMwTrigger}},
    {{"F", "speed", "Hz", eMwHz   }, {"T",  "start",        "",   eMwTrigger}},
    {{"P", "phase", "",   eMwSound}, NOT_USED},
    {{"F", "speed", "Hz", eMwHz   }, {"F2", "second speed", "Hz", eMwHz     }},
};
static const tMwInput    kMasterInput[]   = {
    {"SL", "left", "", eMwOut}, {"SR", "right", "", eMwOut},
    AMOUNT("I", "which response, 0 to 3"), AMOUNT("M", "mix"),
    AMOUNT("R", "dial"), AMOUNT("R", "dial"),
    AMOUNT("I", "which response, 0 to 3"), AMOUNT("M", "mix"),
    AMOUNT("M", "dry share"),{"L",  "left", "", eMwOut}, {"R",  "right", "", eMwOut},
};
static const tMwInput    kNone            = NOT_USED;

const tMwBlock * mw_block(int block) {
    return ((block >= 0) && (block < MW_BLOCKS)) ? &kBlocks[block] : &kBlocks[0];
}

int mw_block_of_column(int column) {
    for (int b = 0; b < MW_BLOCKS; b++) {
        if ((column >= 0) && (column >= kBlocks[b].firstColumn) && (column <= kBlocks[b].lastColumn)) {
            return b;
        }
    }

    return -1;
}

int mw_block_of_row(int row) {
    for (int b = 0; b < MW_BLOCKS; b++) {
        if ((row >= 0) && (row >= kBlocks[b].firstRow) && (row <= kBlocks[b].lastRow)) {
            return b;
        }
    }

    return -1;
}

static int oscfil_type(const tMatrixSound * s, int n) {   // n from 0
    uint8_t t = s->setting[72 + n];

    return (t < COUNT(kOscFil)) ? t : 0;
}

static const char * bank_name(const tMatrixSound * s, int bank) {
    uint8_t t = s->setting[91 + bank];

    if (bank == 2) {
        return (t < COUNT(kBankC)) ? kBankC[t] : "?";
    }
    return (t < COUNT(kBank)) ? kBank[t] : "?";
}

void mw_block_name(const tMatrixSound * s, int block, char * out, size_t size) {
    static const char *const kRow1[] = {"Audio in", "Delay taps 1, 2", "Audio in, taps"};
    static const char *const kRow2[] = {"Master's sum", "Delay taps 3, 4", "Sum, taps", "Audio in 2", "Audio in, taps"};

    if (block < kBlockBankA) {
        snprintf(out, size, "Osc/Filter %d (%s)", block + 1, kOscFil[oscfil_type(s, block)]);
    } else if (block <= kBlockBankC) {
        snprintf(out, size, "Bank %c (%s)", (char)('A' + block - kBlockBankA), bank_name(s, block - kBlockBankA));
    } else if (block < kBlockNoise) {
        snprintf(out, size, "Shape %d", block - kBlockSg1 + 1);
    } else {
        switch (block) {
            case kBlockNoise:   snprintf(out, size, "Noise");
                break;

            case kBlockAudio:   snprintf(out, size, "%s", kRow1[(s->setting[106] < 3) ? s->setting[106] : 0]);
                break;

            case kBlockSubmix:  snprintf(out, size, "%s", kRow2[(s->setting[107] < 5) ? s->setting[107] : 0]);
                break;

            case kBlockMaster:  snprintf(out, size, "Master out");
                break;

            case kBlockConv1:   snprintf(out, size, "Convolution 1");
                break;

            case kBlockRecirc:  snprintf(out, size, "Recirculator");
                break;

            case kBlockConv2:   snprintf(out, size, "Convolution 2");
                break;

            default:            snprintf(out, size, "Dry out");
                break;
        }
    }
}

// notes §7: the columns whose use a choice of the bank's decides; NULL for the rest
static const tMwInput * chosen_column(const tMatrixSound * s, int bank, uint8_t type, int k) {
    uint8_t one = s->setting[(bank == 0) ? 95 : 94];   // ColModeA1, B1
    uint8_t two = s->setting[(bank == 0) ? 97 : 96];

    if (type == 1) {                                     // BiqGraph: with 2T, two others change too
        if ((k == 3) || (k == 4)) {
            return (one == 2) ? ((k == 3) ? &kDecay : &kPluck) : NULL;
        }
        return (k == 5) ? &kGraph1[two % COUNT(kGraph1)] : ((k == 6) ? &kGraph2[one % COUNT(kGraph2)] : NULL);
    }

    if ((type == 5) && (k == 7)) {
        return &kWaveDuty[one & 1];
    }

    if ((type == 7) && (k >= 2)) {
        const tMwInput *const kColumns[] = {&kSpacing[two % COUNT(kSpacing)], &kWidth, &kWidthSpread[one & 1], &kCentre, &kPlace, &kStretch};

        return kColumns[k - 2];
    }

    if ((type == 9) && (k >= 4)) {
        uint8_t chosen = s->kinetic[bank][k - 4];

        return &kKinetic[(chosen < COUNT(kKinetic)) ? chosen : 0];
    }

    if ((type == 10) && (k >= 2)) {
        const tMwInput *const kColumns[] = {&kSpacing[one & 1], &kWidth, &kAdditive2[two % COUNT(kAdditive2)], &kCentre, &kPlace, &kStretch};

        return kColumns[k - 2];
    }
    return NULL;
}

const tMwInput * mw_input(const tMatrixSound * s, int column) {
    static tMwInput recirc;
    int             block = mw_block_of_column(column);
    int             k     = (block >= 0) ? (column - kBlocks[block].firstColumn) : 0;

    if (block < 0) {
        return &kNone;
    }

    if (block < kBlockBankA) {
        return &kOscFilInput[oscfil_type(s, block)][k];
    }

    if (block <= kBlockBankC) {   // notes §6
        int     bank = block - kBlockBankA;
        uint8_t t    = s->setting[91 + bank];

        if (bank == 2) {
            if (t == 5) {
                return (k == 7) ? &kWaveDuty[s->setting[94] & 1] : &kBankInput[t][k];
            }
            return (t < COUNT(kDelayInput)) ? &kDelayInput[t][k] : ((t == 7) || (t > 8)) ? &kUnnamed[k] : &kBankInput[t][k];
        }

        if (((t == 0) || (t == 3)) && (k >= 2)) {
            uint8_t chosen = s->selected[bank][k - 2];

            if ((t == 3) && (chosen == 7)) {
                return &kPhaseSpread;
            }
            return (chosen < COUNT(kChosen)) ? &kChosen[chosen] : &kUnnamed[k];
        }

        if (chosen_column(s, bank, t, k) != NULL) {
            return chosen_column(s, bank, t, k);
        }

        if ((t >= COUNT(kBankInput)) || ((t == 10) && (k > 1)) || ((t == 7) && (k > 1)) || ((t == 9) && (k > 3)) || ((t == 1) && (k == 7))) {
            return &kUnnamed[k];
        }
        return &kBankInput[t][k];
    }

    if (block < kBlockNoise) {
        return &kSgInput[s->setting[100 + block - kBlockSg1] & 3][k];
    }

    if (block == kBlockRecirc) {
        static const char *const kSymbol[] = {"R1", "R2", "R3", "R4", "R5", "R6", "M"};
        static const char *const kName[]   = {"dial 1", "dial 2", "dial 3", "dial 4", "dial 5", "dial 6", "mix"};
        uint8_t                  dial      = s->setting[3 + k];

        dial   = (dial < 7) ? dial : 6;
        recirc = (tMwInput){
            kSymbol[dial], kName[dial], "", eMwAmount
        };
        return &recirc;
    }
    return &kMasterInput[column];
}

void mw_input_name(const tMatrixSound * s, int column, char * out, size_t size) {
    char block[48];

    mw_block_name(s, mw_block_of_column(column), block, sizeof(block));
    snprintf(out, size, "%s: %s", block, mw_input(s, column)->name);
}

void mw_row_name(const tMatrixSound * s, int row, char * out, size_t size) {
    static const char *const kRow1[][2] = {{"Audio in, left", "Audio in, right"}, {"Delay tap 1", "Delay tap 2"}, {"Audio in, mono", "Delay taps 1 + 2"}};
    static const char *const kRow2[][2] = {
        {"Master's sum, left", "Master's sum, right"}, {"Delay tap 3", "Delay tap 4"}, {"Master's sum, mono", "Delay taps 3 + 4"}, {"Audio in, left", "Audio in, right"}, {"Audio in, mono", "Delay taps 3 + 4"}
    };

    if ((row >= 9) && (row <= 10)) {
        snprintf(out, size, "%s", kRow1[(s->setting[106] < 3) ? s->setting[106] : 0][row - 9]);
    } else if ((row >= 11) && (row <= 12)) {
        snprintf(out, size, "%s", kRow2[(s->setting[107] < 5) ? s->setting[107] : 0][row - 11]);
    } else if (row >= 13) {
        snprintf(out, size, "%s", (row <= 14) ? "Plus" : ((row == 15) ? "Minus" : "All of it times"));
    } else {
        mw_block_name(s, mw_block_of_row(row), out, size);
    }
}

bool mw_block_used(const tMatrixSound * s, int block) {
    const tMwBlock * b = mw_block(block);

    for (int r = 0; r < HAKEN_ROWS; r++) {
        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            if ((s->cell[r][c] & (MW_MUTED - 1)) && (((r >= b->firstRow) && (r <= b->lastRow)) || ((c >= b->firstColumn) && (c <= b->lastColumn)))) {
                return true;
            }
        }
    }

    return false;
}

// ---- A formula in words: notes §2 ---------------------------------------------------------------------------------------------

typedef struct {
    double k;               // times this; the text without it
    char   at[MW_TEXT];
    size_t n;
    int    terms;           // 0: nothing at all
} tWords;

static void say(tWords * w, const char * s) {
    int n = snprintf(w->at + w->n, sizeof(w->at) - w->n, "%s", s);

    w->n += (size_t)n;
    w->n  = (w->n < sizeof(w->at)) ? w->n : (sizeof(w->at) - 1);
}

static void number(double v, char * out, size_t size) {
    snprintf(out, size, "%.3g", v);
}

void mw_formula_name(int formula, char * out, size_t size) {
    if ((formula >= 1) && (formula <= 22)) {
        snprintf(out, size, "%c", (char)('A' + formula - 1));
    } else if ((formula >= 23) && (formula <= 44)) {
        snprintf(out, size, "%c'", (char)('A' + formula - 23));
    } else {
        snprintf(out, size, "-");
    }
}

static void macro_name(const tMatrixSound * s, int macro, char * out, size_t size) {   // from 1
    static const char *const kRoman[] = {"i", "ii", "iii", "iv", "v", "vi"};

    if ((macro >= 1) && (macro <= 6)) {
        if ((s->macro[macro] != NULL) && (s->macro[macro][0] != '\0')) {
            snprintf(out, size, "%s", s->macro[macro]);
        } else {
            snprintf(out, size, "macro %s", kRoman[macro - 1]);
        }
    } else {
        snprintf(out, size, "m%d", macro);
    }
}

double mw_signed(const uint8_t * record, int valueId, int negId) {
    return (record[valueId] / 100.0) - (record[negId] ? 1.0 : 0.0);
}

void mw_set_signed(int hundredths, uint8_t * value, uint8_t * negative) {
    hundredths = (hundredths < -100) ? -100 : ((hundredths > 127) ? 127 : hundredths);
    *negative  = (hundredths < 0) ? 1 : 0;
    *value     = (uint8_t)((hundredths < 0) ? (hundredths + 100) : hundredths);
}

static double multiplier(uint8_t v) {
    static const double kMultiplier[] = {0.001, 0.01, 0.1, 1.0, 10.0, 100.0, 1000.0, 1.0};

    return kMultiplier[v & 7];
}

static tWords one(double k, const char * a, const char * b) {   // a number and up to two names, multiplied
    tWords w = {.k = k, .terms = (k != 0.0) ? 1 : 0};

    say(&w, a);
    say(&w, ((a[0] != '\0') && (b[0] != '\0')) ? " x " : "");
    say(&w, b);
    return w;
}

static tWords whole(tWords w) {   // the number said too
    tWords to = {.k = 1.0, .terms = w.terms};
    char   text[24];

    if ((w.terms != 0) && ((w.k != 1.0) || (w.n == 0))) {
        number(w.k, text, sizeof(text));
        say(&to, text);

        if (w.n != 0) {
            say(&to, (w.terms > 1) ? " x (" : " x ");
            say(&to, w.at);
            say(&to, (w.terms > 1) ? ")" : "");
            to.terms = 1;
        }
        return to;
    }
    return w;
}

static tWords gate_words(const tMatrixSound * s, const uint8_t * f) {   // the W part
    static const char *const kShape[] = {
        "ramp up", "ramp down", "pulse", "end pulse", "triangle", "hann", "rise", "steep rise", "fall", "steep fall", "square", "sine"
    };
    tWords                   none     = {.k = 1.0};
    char                     source[48] = "", scale[48] = "";
    double                   v        = mw_signed(f, kIdHeightW, 13) * multiplier(f[kIdMultW]);
    uint8_t                  from     = f[kIdSgW];

    if (v == 0.0) {
        return none;
    }

    if (from == 1) {
        snprintf(source, sizeof(source), "gate");
    } else if ((from >= 2) && (from <= 11)) {
        char held[24] = "sample of ", name[8];

        if (f[kIdShapeW] >= 13) {
            mw_formula_name(f[kIdShapeW] - 12, name, sizeof(name));
            snprintf(held, sizeof(held), "sample of %s", name);
        } else if (f[kIdShapeW] == 12) {
            snprintf(held, sizeof(held), "sample of its row");
        }
        snprintf(source, sizeof(source), "shape %d%s %s", ((from - 2) % 5) + 1, (from >= 7) ? "b" : "", (f[kIdShapeW] < 12) ? kShape[f[kIdShapeW]] : held);
    } else if (from == 12) {
        snprintf(source, sizeof(source), "delayed value %d", (f[kIdShapeW] & 3) + 1);
    } else if (from == 13) {
        snprintf(source, sizeof(source), "its row's level");
    }

    if ((f[kIdScaleW] == 1) || (f[kIdScaleW] == 2)) {
        macro_name(s, f[kIdSWMacr] + 1, scale, sizeof(scale));
        v *= (f[kIdScaleW] == 2) ? 127.0 : 1.0;
    } else if (f[kIdScaleW] > 2) {
        snprintf(scale, sizeof(scale), "%s", (const char *[]){"share per finger", "voice number", "only voice 1", "share per voice"}
                 [(f[kIdScaleW] < 7) ? (f[kIdScaleW] - 3) : 3]);
    }
    return one(v, source, scale);
}

typedef struct {
    int from, fromNeg, to, toNeg, mult, macro, init, curve;
} tHand;

static const tHand kHand[3] = {                       // X, Y, Z
    {kIdVBegX, kIdNegBegX, kIdVEndX, kIdNegEndX, kIdMultX, kIdXMacr, 4, kIdTransX},
    {kIdVBegY,         19, kIdVEndY,         21, kIdMultY, kIdYMacr, 5, kIdTransY},
    {kIdVBegZ, kIdNegBegZ, kIdVEndZ, kIdNegEndZ, kIdMultZ, kIdZMacr, 6, kIdTransZ},
};

static tWords hand_words(const tMatrixSound * s, const uint8_t * f, int which) {
    static const char *const kName[] = {"key pitch", "Y", "Z pressure"};
    static const char *const kInit[] = {"", "first ", "change of ", "relative ", "", "first ", "change of ", "relative "};
    const tHand *            h       = &kHand[which];
    tWords                   w       = {.k = 1.0};
    char                     name[48], macro[48] = "", a[24], b[24];
    double                   from = mw_signed(f, h->from, h->fromNeg), to = mw_signed(f, h->to, h->toNeg), m = multiplier(f[h->mult]);

    if ((from == 0.0) && (to == 0.0)) {
        return w;
    }
    w.terms = 1;

    if (f[h->macro] != 0) {   // notes §2: a macro in the hand's place
        macro_name(s, f[h->macro], macro, sizeof(macro));
    }

    if (from == to) {
        return one(from * m, macro, "");
    }
    snprintf(name, sizeof(name), "%s%s", ((which == 2) && (f[h->init] >= 3)) ? "release " : kInit[f[h->init] & 7], kName[which]);

    if (macro[0] != '\0') {
        snprintf(name, sizeof(name), "%s", macro);
    }

    if (((which == 0) && (f[h->curve] <= 1)) || ((from == 0.0) && (to == 1.0))) {
        if ((which == 0) && (f[h->curve] == TRANS_KHZ)) {   // notes §2: from a zero point under the keys
            m *= pow(2.0, (60 - f[kIdZeroX]) / 12.0);
        }
        return one(m * ((from == 0.0) ? to : 1.0), name, "");
    } else {
        number(from * m, a, sizeof(a));
        number(to * m, b, sizeof(b));
        say(&w, name);
        say(&w, " ");
        say(&w, a);
        say(&w, " to ");
        say(&w, b);
    }
    return w;
}

static tWords plus(tWords a, tWords b) {
    if ((a.terms == 0) || (b.terms == 0)) {
        return (a.terms == 0) ? b : a;
    }
    a        = whole(a);
    b        = whole(b);
    say(&a, " + ");
    say(&a, b.at);
    a.terms += b.terms;
    return a;
}

static tWords bracketed(tWords a) {
    tWords w = {.k = a.k, .terms = 1};

    if (a.terms > 1) {
        say(&w, "(");
        say(&w, a.at);
        say(&w, ")");
        return w;
    }
    return a;
}

static tWords times(tWords a, tWords b) {
    tWords none = {.k = 1.0};

    if ((a.terms == 0) || (b.terms == 0)) {
        return none;
    }

    if ((a.n == 0) || (b.n == 0)) {
        tWords w = (a.n == 0) ? b : a;

        w.k = a.k * b.k;
        return w;
    }
    a       = bracketed(a);
    b       = bracketed(b);
    a.k    *= b.k;
    say(&a, " x ");
    say(&a, b.at);
    a.terms = 1;
    return a;
}

static void other_value(const tMatrixSound * s, uint8_t v, char * out, size_t size) {   // idAncVal's
    static const char *const kConstant[] = {"0", "0.25", "0.5", "1", "1.5", "2", "3", "4", "5", "10"};

    if (v < 10) {
        snprintf(out, size, "%s", kConstant[v]);
    } else if (v < 54) {
        mw_formula_name(v - 9, out, size);
    } else if (v < 126) {
        macro_name(s, v - 53, out, size);
    } else {
        snprintf(out, size, "MIDI clock");
    }
}

static tWords then(const tMatrixSound * s, tWords w, uint8_t op, uint8_t value) {   // one ancillary operation
    static const double      kValue[] = {0.0, 0.25, 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 10.0};
    static const char *const kOp[]    = {"", " made positive x ", " inverted x ", " / ", "", " - ", " to the power ", " log ", " modulo ", " in steps of ", " at most ", " at least ", " crossing "};
    bool                     constant = (value < COUNT(kValue));
    char                     text[48];

    other_value(s, value, text, sizeof(text));

    if (op == ANC_MUL) {
        return times(w, constant ? one(kValue[value], "", "") : one(1.0, text, ""));
    }

    if (op == ANC_ADD) {
        return plus(w, constant ? one(kValue[value], "", "") : one(1.0, text, ""));
    }

    if ((op == ANC_DIV) && constant && (kValue[value] != 0.0)) {
        w.k /= kValue[value];
        return w;
    }

    if ((op == ANC_SUB) && constant && (kValue[value] == 0.0)) {
        return w;
    }

    if (op >= COUNT(kOp)) {
        return w;
    }

    if (w.terms == 0) {
        say(&w, "0");
        w.k = 1.0;
    }
    w       = whole(w);
    w       = (op == ANC_SUB) ? w : bracketed(w);
    say(&w, kOp[op]);
    say(&w, text);
    w.terms = (op == ANC_SUB) ? 2 : 1;
    return w;
}

void mw_formula_words(const tMatrixSound * s, int formula, char * out, size_t size) {
    static const char *const kDomain[] = {"", "gate part", "pitch part", "Y part", "pressure part"};
    const uint8_t *          f         = s->formula[((formula >= 1) && (formula < HAKEN_FORMULAS)) ? formula : 0];
    tWords                   w, x, y, z, all;

    out[0] = '\0';

    if ((formula < 1) || (formula >= HAKEN_FORMULAS)) {
        return;
    }

    if (!s->known[formula]) {
        snprintf(out, size, "not read yet");
        return;
    }
    w      = gate_words(s, f);
    x      = hand_words(s, f, 0);
    y      = hand_words(s, f, 1);
    z      = hand_words(s, f, 2);

    switch (f[kIdFormOp]) {
        case 1:  all = times(w, plus(plus(x, y), z));
            break;

        case 2:  all = times(plus(plus(w, x), y), z);
            break;

        case 3:  all = times(plus(w, x), plus(y, z));
            break;

        case 4:  all = plus(times(w, x), times(y, z));
            break;

        default: all = plus(plus(plus(w, x), y), z);
            break;
    }

    if ((f[7] >= 1) && (f[7] <= 4)) {   // the ancillary operations on one part only
        tWords part = one(1.0, kDomain[f[7]], "");

        part = whole(then(s, then(s, part, f[kIdAncOp], f[kIdAncVal]), f[kIdAncOp2], f[kIdAncVal2]));
        all  = whole(all);

        if (strcmp(part.at, kDomain[f[7]]) != 0) {
            say(&all, " (");
            say(&all, part.at);
            say(&all, ")");
        }
    } else {
        all = whole(then(s, then(s, all, f[kIdAncOp], f[kIdAncVal]), f[kIdAncOp2], f[kIdAncVal2]));
    }

    if (all.terms == 0) {
        all.n = 0;
        say(&all, "0");
    }

    if (f[kIdPersist] >= 30) {
        say(&all, ", dies away slowly");
    }

    if (f[kIdInterp] >= 80) {
        say(&all, ", glides");
    }

    if (f[kIdBlend] != 0) {
        say(&all, ", blends to a second set");
    }
    snprintf(out, size, "%s", all.at);
}

void mw_amount_words(const tMatrixSound * s, int row, int column, char * out, size_t size) {
    uint8_t v = s->cell[row][column] & (MW_MUTED - 1);
    char    name[8];

    if ((v >= 1) && (v < HAKEN_FORMULAS)) {
        mw_formula_name(v, name, sizeof(name));
        snprintf(out, size, "%s", name);
    } else if ((v >= 45) && (v <= 48)) {
        snprintf(out, size, "%s", (const char *[]){"gate (W)", "key pitch (X)", "Y", "Z pressure"}
                 [v - 45]);
    } else if (v == MW_DECIMAL) {
        number(s->digits[row][column] / 10000.0, out, size);
    } else if ((v >= 50) && (v <= 58)) {
        snprintf(out, size, "%d", v - 49);
    } else if (v != 0) {
        snprintf(out, size, "%s", (v == 59) ? "itself, squared" : "itself, cubed");
    } else {
        out[0] = '\0';
    }
}

// ---- Which formulas are taken: notes §3 ----------------------------------------------------------------------------------------

int mw_formula_places(const tMatrixSound * s, int formula) {
    int n = 0;

    for (int r = 0; r < HAKEN_ROWS; r++) {
        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            n += ((s->cell[r][c] & (MW_MUTED - 1)) == formula) ? 1 : 0;
        }
    }

    return n;
}

static void take(bool * taken, int formula) {
    if ((formula >= 1) && (formula < HAKEN_FORMULAS)) {
        taken[formula] = true;
    }
}

void mw_taken(const tMatrixSound * s, bool taken[HAKEN_FORMULAS]) {   // by the matrix or by another formula we have read
    memset(taken, 0, HAKEN_FORMULAS * sizeof(taken[0]));

    for (int f = 1; f < HAKEN_FORMULAS; f++) {
        const uint8_t * v = s->formula[f];

        if (mw_formula_places(s, f) > 0) {
            taken[f] = true;
        }

        if (!s->known[f]) {
            continue;
        }

        for (int i = 0; i < 2; i++) {
            uint8_t other = v[(i == 0) ? kIdAncVal : kIdAncVal2];

            if ((other >= 10) && (other < 54)) {
                take(taken, other - 9);
            }
        }

        if ((v[kIdSgW] >= 2) && (v[kIdSgW] <= 11)) {
            take(taken, v[kIdShapeW] - 12);
            take(taken, v[117] - 3);        // idPhaseW
        }

        if (v[kIdBlend] == 2) {
            take(taken, v[kIdBlMacForm]);
            take(taken, v[kIdBlMacForm] + 1);   // notes §3: counted from 0 or 1
        }
    }

    if (s->setting[2] == 2) {   // note velocity from formula V
        taken[22] = true;
    }
}

int mw_free_formula(const tMatrixSound * s) {
    bool taken[HAKEN_FORMULAS];
    int  found = 0;

    mw_taken(s, taken);

    for (int f = HAKEN_FORMULAS - 1; f >= 1; f--) {
        if (taken[f] && !s->known[f]) {   // it may use others
            return 0;
        }
        found = taken[f] ? found : f;
    }

    return found;
}

// ---- Ready made ---------------------------------------------------------------------------------------------------------------

uint8_t mw_first_value(const tMatrixSound * s, int row, int column, uint16_t * digits) {
    *digits = 0;

    switch (mw_input(s, column)->kind) {
        case eMwOut:
        case eMwTrigger: return 45;                                   // the gate

        case eMwKhz:     return (row == 13) || (row == 14) ? 46 : 50; // the key's pitch, or 1

        case eMwHz:
        case eMwSound:   return 50;

        default:         break;
    }
    *digits = 5000;
    return MW_DECIMAL;
}

typedef enum {
    eMakeAmount,
    eMakeGate,
    eMakePitch,
    eMakePressure,
    eMakeY,
    eMakeMacro,     // six
    eMakeShape = eMakeMacro + 6,
} tMake;

static const struct {
    const char * name;
    uint8_t      type, shape, height, rate;                                             // rate: the F column's constant
} kShapes[] = {
    {"New: wobble around 0 (shape %d)",            0, SHAPE_SINE,              20, 54}, // 5 Hz
    {"New: wobble from 0 to 1 (shape %d)",         0,               5, HEIGHT_ONE, 54},
    {"New: fall from 1 to 0, each key (shape %d)", 1, SHAPE_RAMP_DOWN, HEIGHT_ONE, 51}, // half a second
    {"New: rise from 0 to 1, each key (shape %d)", 1, SHAPE_RAMP_UP,   HEIGHT_ONE, 53},
};

static int free_shape(const tMatrixSound * s) {   // 1 to 5; 0: none
    for (int n = 0; n < 5; n++) {
        bool taken = mw_block_used(s, kBlockSg1 + n);

        for (int f = 1; (f < HAKEN_FORMULAS) && !taken; f++) {
            taken = s->known[f] && ((s->formula[f][kIdSgW] == (2 + n)) || (s->formula[f][kIdSgW] == (7 + n)));
        }

        if (!taken) {
            return n + 1;
        }
    }

    return 0;
}

int mw_recipes(void) {
    return eMakeShape + COUNT(kShapes);
}

const char * mw_recipe_name(const tMatrixSound * s, int recipe) {
    static const char *const kPlain[] = {"New: a fixed amount", "New: gate, with an amount", "New: key pitch, kHz", "New: Z pressure while the key is down", "New: Y while the key is down"};
    static char              text[80];
    char                     macro[48];

    if (mw_free_formula(s) == 0) {
        return NULL;
    }

    if (recipe < eMakeMacro) {
        return kPlain[recipe];
    }

    if (recipe < eMakeShape) {
        macro_name(s, recipe - eMakeMacro + 1, macro, sizeof(macro));
        snprintf(text, sizeof(text), "New: %s", macro);
        return text;
    }

    if ((recipe >= mw_recipes()) || (free_shape(s) == 0)) {
        return NULL;
    }
    snprintf(text, sizeof(text), kShapes[recipe - eMakeShape].name, free_shape(s));
    return text;
}

static void set_w(uint8_t * f, uint8_t source, uint8_t height) {
    f[kIdSgW]     = source;
    f[kIdHeightW] = height;
}

int mw_recipe(const tMatrixSound * s, int recipe, tMwEdit * edits, int * formula) {
    static uint8_t f[128];
    int            n     = 0;
    int            shape = free_shape(s);

    *formula = mw_free_formula(s);

    if ((*formula == 0) || (recipe < 0) || (recipe >= mw_recipes()) || ((recipe >= eMakeShape) && (shape == 0))) {
        return 0;
    }
    haken_formula_fresh(f);

    if (recipe == eMakePitch) {   // templateParts' own: the key in kHz
        f[kIdTransX]  = TRANS_KHZ;
        f[kIdMultX]   = MULT_1;
        f[kIdZeroX]   = PITCH_ZERO;
        f[kIdAncVal]  = ANC_QUARTER;
        f[kIdAncVal2] = ANC_QUARTER;
        f[kIdVEndX]   = HEIGHT_ONE;
    } else if (recipe < eMakeMacro) {
        set_w(f, (recipe == eMakeAmount) ? 0 : SG_GATED, HEIGHT_ONE);

        if (recipe == eMakePressure) {
            f[kIdFormOp] = FORM_W_TIMES_SUM;
            f[kIdTransZ] = TRANS_LINEAR;
            f[kIdVEndZ]  = HEIGHT_ONE;
        } else if (recipe == eMakeY) {
            f[kIdFormOp] = FORM_W_TIMES_SUM;
            f[kIdVEndY]  = HEIGHT_ONE;
            f[kIdHBegY]  = 0;            // all of its travel
            f[kIdHEndY]  = 12;
        }
    } else if (recipe < eMakeShape) {
        set_w(f, 0, HEIGHT_ONE);
        f[kIdScaleW] = SCALE_MACRO;
        f[kIdSWMacr] = (uint8_t)(recipe - eMakeMacro);
    } else {
        int which = recipe - eMakeShape, column = kBlocks[kBlockSg1 + shape - 1].firstColumn;

        set_w(f, (uint8_t)(SG_FIRST + shape - 1), kShapes[which].height);
        f[kIdShapeW] = kShapes[which].shape;
        f[kIdInterp] = 4;
        edits[n++]   = (tMwEdit){
            eMwSetting, 0, (uint8_t)(100 + shape - 1), kShapes[which].type, 0, NULL
        };
        edits[n++]   = (tMwEdit){
            eMwCell, 13, (uint8_t)column, kShapes[which].rate, 0, NULL
        };
        edits[n++]   = (tMwEdit){
            eMwCell, 13, (uint8_t)(column + 1), 45, 0, NULL
        };
    }
    edits[n++] = (tMwEdit){
        eMwFormula, (uint8_t)*formula, 0, 0, 0, f
    };
    return n;
}
