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

// Notes: Docs/code-notes/hakenPages.c.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hakenPages.h"
#include "hakenShared.h"
#include "hakenEditor.h"
#include "osmoserHelp.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "contextMenu.h"

#define COUNT(a)    (sizeof(a) / sizeof((a)[0]))
#define MAX_ITEMS        (200)
#define PAGE_CONTROLS    (64)
#define PAGE_SECTIONS    (12)
#define BANK_B_STREAM    (24)          // the bank streams hold A's settings, then B's
#define MIDDLE_C_NN      (60)

static const tRgb kIn     = {0.85, 0.60, 0.35};
static const tRgb kShape  = {0.80, 0.45, 0.40};
static const tRgb kSpace  = {0.45, 0.65, 0.85};
static const tRgb kOut    = {0.85, 0.80, 0.45};
static const tRgb kPlay   = {0.50, 0.75, 0.50};
static const tRgb kColumn = {0.65, 0.55, 0.80};

// ---------------------------------------------------------------------------------------------------------------
// What a control sets (notes §1)

typedef enum {
    eOwnBank = eStores,      // which bank the page shows: nothing of the sound's
    eOwnStores
} tOwnStore;

typedef enum {
    eForA = 0,               // the id is the whole of it
    eForStream,              // + 24 for Bank B
    eForPair                 // the id is Bank A's, and idB Bank B's (Bank C has B's, notes §3)
} tPerBank;

typedef void (*tShow)(int value, char * out, size_t size);

typedef struct {
    const char *        section;
    const tRgb *        colour;
    const char *        label;
    uint8_t             store;
    uint8_t             id;
    int                 lo, hi, initial;
    const char *const * names;             // a list, or a two-way button: its entries from lo
    const uint8_t *     values;            // and what each of them is, where they do not follow on
    tShow               show;              // a dial's value in words
    uint8_t             bit;               // one bit of the value
    tPerBank            perBank;
    uint8_t             idB;
    uint32_t            banks;             // BANKS: the types of bank it is for, a bit each
    bool (*shown)(void);
    const char * (*name)(void);            // a label that depends on another setting
} tItem;

static int gBank;          // the one BANKS shows

// ---------------------------------------------------------------------------------------------------------------
// Values in words

static void show_percent(int v, char * out, size_t size) {
    snprintf(out, size, "%d%%", (int)lround((v * 100.0) / 127.0));
}

static void show_level(int v, char * out, size_t size) {
    snprintf(out, size, "%d", v);
}

static void show_centred(int v, char * out, size_t size) {
    snprintf(out, size, "%+d", v - 64);
}

static void show_cents(int v, char * out, size_t size) {
    snprintf(out, size, "%+d ct", v - 64);
}

static void show_tilt(int v, char * out, size_t size) {
    if (v == 64) {
        snprintf(out, size, "Flat");
    } else {
        snprintf(out, size, "%s %d", (v < 64) ? "Dark" : "Bright", (v < 64) ? (64 - v) : (v - 64));
    }
}

static void show_eq_hz(int v, char * out, size_t size) {           // 120 Hz to 15 kHz, in octaves
    double hz = 120.0 * pow(15000.0 / 120.0, v / 127.0);

    snprintf(out, size, (hz < 1000.0) ? "%.0f Hz" : "%.1f kHz", (hz < 1000.0) ? hz : (hz / 1000.0));
}

static void show_note(int v, char * out, size_t size) {
    static const char *const kNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

    snprintf(out, size, "%s%d", kNames[v % 12], (v / 12) - 1);
}

static void show_touch_area(int v, char * out, size_t size) {
    if (v <= 16) {
        snprintf(out, size, "None");
    } else {
        show_note(v, out, size);
    }
}

static void show_transpose(int v, char * out, size_t size) {       // middle C's note: lower sounds lower
    snprintf(out, size, "%+d st", v - MIDDLE_C_NN);
}

static void show_bend(int v, char * out, size_t size) {
    if (v > 96) {
        snprintf(out, size, "96, ch1 %d", v - 95);
    } else {
        snprintf(out, size, "%d st", v);
    }
}

static void show_controller(int v, char * out, size_t size) {
    static const struct {
        uint8_t      cc;
        const char * name;
    } kNamed[] = {
        { 0, "None"}, { 1, "Mod wheel"  }, { 2, "Breath" }, { 4, "Foot"   }, { 7, "Volume"   }, { 8, "Octave"     }, { 9, "Mono"      }, {10, "Fine tune"}, {11, "Expression"},
        {12, "i"   }, {13, "ii"         }, {14, "iii"    }, {15, "iv"     }, {16, "v"        }, {17, "vi"         }, {18, "Post"      }, {19, "Audio in" }, {24, "Recirc mix"},{25, "Rounding"},
        {26, "Pre" }, {31, "Next preset"}, {64, "Sustain"}, {65, "Stretch"}, {66, "Sostenuto"}, {69, "Sostenuto 2"}, {74, "Brightness"},
    };

    for (uint32_t i = 0; i < COUNT(kNamed); i++) {
        if (kNamed[i].cc == v) {
            snprintf(out, size, "%s", kNamed[i].name);
            return;
        }
    }

    snprintf(out, size, "cc %d", v);
}

static void show_front_back(int v, char * out, size_t size) {
    if (v == 127) {
        snprintf(out, size, "74, no shelf");
    } else {
        show_controller(v, out, size);
    }
}

static void show_pressure(int v, char * out, size_t size) {
    if (v == 69) {
        snprintf(out, size, "Pressure");
    } else if (v == 70) {
        snprintf(out, size, "MPE+");
    } else if (v == 127) {
        snprintf(out, size, "MPE");
    } else {
        show_controller(v, out, size);
    }
}

static void show_voices(int v, char * out, size_t size) {
    snprintf(out, size, "%d", v);
}

static void show_time(int v, char * out, size_t size) {            // 50 ms x 2^n
    double s = 0.05 * pow(2.0, v);

    snprintf(out, size, (s < 1.0) ? "%.0f ms" : "%.1f s", (s < 1.0) ? (s * 1000.0) : s);
}

// notes §4: the BiqBank and SineBank settings run 0 to 100 over the Guide's ranges
static void show_to_2(int v, char * out, size_t size) {
    snprintf(out, size, "%.2f", v / 50.0);
}

static void show_to_1(int v, char * out, size_t size) {
    snprintf(out, size, "%.2f", v / 100.0);
}

static void show_ratio(int v, char * out, size_t size) {
    if (v == 50) {
        snprintf(out, size, "Even");
    } else {
        snprintf(out, size, "%+.2f", (v - 50) / 50.0);
    }
}

static void show_centre(int v, char * out, size_t size) {
    snprintf(out, size, "Mode %.1f", 1.0 + (7.0 * v / 100.0));
}

static void show_to_5(int v, char * out, size_t size) {
    snprintf(out, size, "%.2f", v / 20.0);
}

static void show_peak_level(int v, char * out, size_t size) {       // notes §4: none half way up
    snprintf(out, size, "%.1f", (v - 50) / 10.0);
}

static void show_peak_hz(int v, char * out, size_t size) {
    double hz = (v == 0) ? 1000.0 : (440.0 * pow(2.0, (v - 69) / 12.0));

    snprintf(out, size, (hz < 1000.0) ? "%.0f Hz" : "%.2f kHz", (hz < 1000.0) ? hz : (hz / 1000.0));
}

// ---------------------------------------------------------------------------------------------------------------
// Lists

static const char *const kOnOff[]         = {"Off", "On"};
static const char *const kOnOffTurned[]   = {"On", "Off"};
static const char *const kComp[]          = {"Compressor", "Tanh"};
static const char *const kReci[]          = {"Short reverb", "Mod delay", "Swept echo", "Analog echo", "Digital LP", "Digital HP", "Long reverb"};
static const char *      gReciDial[]      = {"Dial 1", "Dial 2", "Dial 3", "Dial 4", "Dial 5", "Dial 6", "Mix"};    // as the type names them
static const char *const kConvData[]      = {
    "Waterphone 1", "Waterphone 2", "Autoharp 1", "Autoharp 2",  "Guitar dark",  "Finger snap", "Wood",      "Metal bright", "Fiber",      "Leather",
    "Metal damped", "Nylon",        "Cloth",      "Eowave gong", "LVDL pyramid", "LVDL gong",   "LVDL onde", "White noise",  "Grey noise",
};
static const char *const kConvIndex[]     = {"Response 1", "Response 2", "Response 3", "Response 4"};
static const char *const kPrio[]          = {"Oldest", "Oldest, reuse", "Lowest chan", "Top 1", "Top 2", "Top 3", "Top 4"};
static const char *const kMono[]          = {
    "Glide, Z", "Legato, Z", "Retrig, Z", "Legato, time", "Retrig, time", "Retrig + lift", "Legato, max Z", "Retrig, max Z", "Retr+lift, max",
};
static const char *const kRound[]         = {"Normal", "On release", "By Y", "By 1 - Y"};
static const char *const kOctave[]        = {"2 down", "1 down", "Normal", "1 up", "2 up"};
static const uint8_t     kOctaveValues[]  = {36, 48, 60, 72, 84};
static const char *const kPedalMode[]     = {"Switch", "Toggle", "Instant"};
static const char *const kNoteMode[]      = {"Fixed 127", "Velocity", "Formula V", "No notes", "Middle C"};
static const char *const kSplit[]         = {"Off", "Poly", "Mono low", "Mono high", "Sound low", "Sound high", "Touch area"};
static const char *const kCvcRange[]      = {"1", "2", "3", "4", "5", "6", "7", "8"};
static const char *const kCvcBase[]       = {"1 voice", "2 voices", "3 voices", "4 voices"};
static const char *const kBanks[]         = {"Bank A", "Bank B", "Bank C"};
static const char *const kBankType[]      = {
    "BiqBank", "BiqGraph", "BiqMouth", "SineBank", "SineSpray", "WaveBank", "HarMan", "ModMan", "CVC", "Kinetic", "Additive",
};
static const char *const kBankCType[]     = {"VoiceDelay", "SummedDelay", "MicroDelay", "FormulaDelay", "SineSpray", "WaveBank", "HarMan", "CVC"};
static const uint8_t     kBankAValues[]   = {0, 1, 2, 3, 4, 5, 6, 7, 9, 10};
static const uint8_t     kBankCValues[]   = {0, 1, 2, 3, 4, 5, 6, 8};
static const char *const kBankAType[]     = {"BiqBank", "BiqGraph", "BiqMouth", "SineBank", "SineSpray", "WaveBank", "HarMan", "ModMan", "Kinetic", "Additive"};
static const char *const kModes[]         = {"8 modes", "16 modes", "24 modes", "32 modes", "40 modes", "48 modes", "Variable"};
static const char *const kPerOctave[]     = {"dB / mode", "dB / octave"};
static const char *const kHeadroom[]      = {"0 dB", "24 dB"};
static const char *const kWave[]          = {"Saw", "Square", "Triangle", "LeCaine"};
static const char *const kWaveColumn[]    = {"Duty offset", "Even / odd"};
static const char *const kGraph1Does[]    = {"Levels", "Pitches"};
static const char *const kGraph2Does[]    = {"Levels", "Widths", "Decay times"};
static const char *const kSpacing[]       = {"Linear", "Curved"};
static const char *const kSpacing3[]      = {"Linear", "Curved", "Level spread"};
static const char *const kAdditive5[]     = {"2nd place", "Deviation", "Partials", "Noise below"};
static const char *const kAdditiveSet[]   = {"Mahling", "Sets 1-10", "Sets 11-20", "Sets 21-30", "Sets 31-40"};
static const char *const kSpectra[]       = {
    "Live",          "Bell",          "Drum",         "Kalimba hard", "Kalimba soft", "Marimba hard",  "Marimba soft",  "mBiraski",  "Metal",     "Sprong",
    "Noise 1",       "Noise 2",       "String tap 1", "String tap 2", "String tap 3", "Viola legato",  "Viola marcato", "Pizz loud", "Pizz snap", "Pizz soft",
    "Spiccato loud", "Spiccato soft", "Alto flute",   "Alto sax",     "Brass",        "Clarinet 1",    "Clarinet 2",    "Flute 1",   "Flute 2",   "Oboe 1",
    "Oboe 2",        "Ukulele 1",     "Ukulele 2",    "Ukulele 3",    "Toy piano 1",  "Toy 1 release", "Toy piano 2",   "Crystal",
};
static const char *const kBiqColumn[]     = {
    "Unused",  "sF spacing", "qF curved", "B width",  "E even/odd", "C centre", "sB spread", "qB curved", "sA level",
    "1F peak", "2F peak",    "3F peak",   "1B width", "2B width",   "3B width", "1A level",  "2A level",  "3A level",
};
static const char *const kKineticColumn[] = {
    "Unused", "A anchor", "K spring", "M mass", "G gravity", "H height", "V viscosity", "E bounce", "P padding", "S slipping", "Q quit",
};
static char              gGridName[72][16];
static const char *      gGridNames[72];
static uint8_t           gGridValues[72];

static void build_grids(void) {        // 0, 1 to 50, 60 to 71 and the user's eight (notes §2)
    static const char *const kKey[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    uint32_t                 n      = 0;

    for (int v = 0; v < 88; v++) {
        if (((v > 50) && (v < 60)) || ((v > 71) && (v < 80))) {
            continue;
        }

        if (v == 0) {
            snprintf(gGridName[n], sizeof(gGridName[n]), "12 equal");
        } else if (v <= 50) {
            snprintf(gGridName[n], sizeof(gGridName[n]), "%d to octave", v);
        } else if (v <= 71) {
            snprintf(gGridName[n], sizeof(gGridName[n]), "Just in %s", kKey[v - 60]);
        } else {
            snprintf(gGridName[n], sizeof(gGridName[n]), "User %d", v - 79);
        }
        gGridNames[n]    = gGridName[n];
        gGridValues[n++] = (uint8_t)v;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Names that depend on another setting

static int reci_type(void) {
    int t = he_get(eStoreMat, 62);

    return (t < 7) ? t : 0;
}

static bool is_reverb(void) {
    return (reci_type() == 0) || (reci_type() == 6);
}

static const char * reci_name(int dial) {
    static const char *const kNames[7][6] = {
        {"Diffuse",   "Damping",  "Darkness", "Decay", "Pre-delay", "High pass"},
        {"Mod depth", "Mod rate", "Feedback", "Time",  "",          ""         },
        {"Noise",     "Offset",   "Feedback", "Time",  "",          ""         },
        {"Mod depth", "Mod rate", "Feedback", "Time",  "",          ""         },
        {"Low pass",  "Offset",   "Feedback", "Time",  "",          ""         },
        {"High pass", "Offset",   "Feedback", "Time",  "",          ""         },
        {"Diffuse",   "Damping",  "Darkness", "Decay", "Pre-delay", "High pass"},
    };

    return kNames[reci_type()][dial];
}

static void name_reci_dials(void) {
    static const char *const kUnused[] = {"Dial 1", "Dial 2", "Dial 3", "Dial 4", "Dial 5", "Dial 6"};

    for (int i = 0; i < 6; i++) {
        gReciDial[i] = (reci_name(i)[0] != '\0') ? reci_name(i) : kUnused[i];
    }
}

static const char * reci_1(void) {
    return reci_name(0);
}

static const char * reci_2(void) {
    return reci_name(1);
}

static const char * reci_3(void) {
    return reci_name(2);
}

static const char * reci_4(void) {
    return reci_name(3);
}

static bool is_tanh(void) {
    return he_get(eStoreMat, 16) == 1;
}

static bool is_compressor(void) {
    return !is_tanh();
}

static const char * comp_first(void) {
    return is_tanh() ? "Drive" : "Threshold";
}

static const char * comp_third(void) {
    return is_tanh() ? "Makeup" : "Ratio";
}

static const char * macro_label_of(uint32_t n) {
    static const char *const kRoman[] = {"i", "ii", "iii", "iv", "v", "vi"};
    static char              label[6][20];

    he_macro_label(n, label[n - 1], sizeof(label[n - 1]));
    return (label[n - 1][0] != '\0') ? label[n - 1] : kRoman[n - 1];
}

static const char * macro_1(void) {
    return macro_label_of(1);
}

static const char * macro_2(void) {
    return macro_label_of(2);
}

static const char * macro_3(void) {
    return macro_label_of(3);
}

static const char * macro_4(void) {
    return macro_label_of(4);
}

static const char * macro_5(void) {
    return macro_label_of(5);
}

static const char * macro_6(void) {
    return macro_label_of(6);
}

static int bank_type(void) {
    return he_get(eStoreMat, (uint8_t)(91 + gBank));
}

static uint32_t bank_bit(void) {       // a bit for A and B's types, and above them Bank C's own
    static const uint32_t kOwn = 16;
    int                   t    = bank_type();

    return ((gBank == 2) && (t < 4)) ? (1u << (kOwn + t)) : (1u << t);
}

static bool on_a(void) {
    return gBank == 0;
}

static bool on_b(void) {
    return gBank == 1;
}

static bool on_c(void) {
    return gBank == 2;
}

static const char * spread_name(void) {
    return (bank_type() == 3) ? "Noise spread" : "Width spread";
}

static const char * spread_2_name(void) {
    return (bank_type() == 3) ? "Phase spread" : "Curved";
}

// ---------------------------------------------------------------------------------------------------------------
// The pages, in the order the sound goes through them (notes §2)

#define BIQ         (1u << 0)
#define GRAPH       (1u << 1)
#define MOUTH       (1u << 2)
#define SINE        (1u << 3)
#define WAVE        (1u << 5)
#define HARMAN      (1u << 6)
#define MODMAN      (1u << 7)
#define KINETIC     (1u << 9)
#define ADDITIVE    (1u << 10)
#define VDELAY      (1u << 16)
#define SDELAY      (1u << 17)
#define MDELAY      (1u << 18)
#define FDELAY      (1u << 19)

/* *INDENT-OFF* */
static const tItem kMaster[] = {
    {"IN",           &kIn,     "Pre",       eStoreCh1, 26, 0, 127, 64, .show = show_percent},
    {"COMPRESSOR",   &kShape,  "Type",      eStoreMat, 16, 0, 1, 0, .names = kComp},
    {"COMPRESSOR",   &kShape,  "Threshold", eStoreCh1, 90, 0, 127, 127, .show = show_percent, .name = comp_first},
    {"COMPRESSOR",   &kShape,  "Attack",    eStoreCh1, 91, 0, 127, 64, .show = show_percent, .shown = is_compressor},
    {"COMPRESSOR",   &kShape,  "Ratio",     eStoreCh1, 92, 0, 127, 64, .show = show_percent, .name = comp_third},
    {"COMPRESSOR",   &kShape,  "Mix",       eStoreCh1, 93, 0, 127, 0, .show = show_percent},
    {"RECIRCULATOR", &kSpace,  "Recirc",    eStoreMat, 15, 0, 1, 0, .names = kOnOffTurned},
    {"RECIRCULATOR", &kSpace,  "Type",      eStoreMat, 62, 0, 6, 0, .names = kReci},
    {"RECIRCULATOR", &kSpace,  "Dial 1",    eStoreCh1, 20, 0, 127, 64, .show = show_percent, .name = reci_1},
    {"RECIRCULATOR", &kSpace,  "Dial 2",    eStoreCh1, 21, 0, 127, 64, .show = show_percent, .name = reci_2},
    {"RECIRCULATOR", &kSpace,  "Dial 3",    eStoreCh1, 22, 0, 127, 64, .show = show_percent, .name = reci_3},
    {"RECIRCULATOR", &kSpace,  "Dial 4",    eStoreCh1, 23, 0, 127, 64, .show = show_percent, .name = reci_4},
    {"RECIRCULATOR", &kSpace,  "Pre-delay", eStoreCh1, 95, 0, 127, 0, .show = show_percent, .shown = is_reverb},
    {"RECIRCULATOR", &kSpace,  "High pass", eStoreCh1, 96, 0, 127, 0, .show = show_percent, .shown = is_reverb},
    {"RECIRCULATOR", &kSpace,  "Mix",       eStoreCh1, 24, 0, 127, 0, .show = show_percent},
    {"RECIRC COLUMNS", &kColumn, "1st moves", eStoreMat, 3, 0, 6, 0, .names = gReciDial},
    {"RECIRC COLUMNS", &kColumn, "2nd moves", eStoreMat, 4, 0, 6, 6, .names = gReciDial},
    {"TILT EQ",      &kOut,    "Tilt",      eStoreCh1, 83, 0, 127, 64, .show = show_tilt},
    {"TILT EQ",      &kOut,    "Frequency", eStoreCh1, 84, 0, 127, 64, .show = show_eq_hz},
    {"TILT EQ",      &kOut,    "Mix",       eStoreCh1, 85, 0, 127, 0, .show = show_percent},
    {"OUT",          &kOut,    "Post",      eStoreCh1, 18, 0, 127, 100, .show = show_percent},
};

#define IR(n, title) \
    {title, &kShape, "Sound",       eStoreConv, 4 + (n),  0, 18, 0, .names = kConvData}, \
    {title, &kShape, "Length",      eStoreConv, 8 + (n),  0, 127, 127, .show = show_percent}, \
    {title, &kShape, "Tune",        eStoreConv, 12 + (n), 0, 127, 64, .show = show_centred}, \
    {title, &kShape, "Width",       eStoreConv, 16 + (n), 0, 127, 64, .show = show_centred}, \
    {title, &kShape, "Left",        eStoreConv, 20 + (n), 0, 127, 127, .show = show_percent}, \
    {title, &kShape, "Right",       eStoreConv, 24 + (n), 0, 127, 127, .show = show_percent}

static const tItem kConvolver[] = {
    {"PRE RECIRC", &kSpace, "Response", eStoreConv, 0, 0, 3, 0, .names = kConvIndex},
    {"PRE RECIRC", &kSpace, "Mix",      eStoreConv, 1, 0, 127, 0, .show = show_percent},
    {"POST RECIRC",  &kSpace, "Response", eStoreConv, 2, 0, 3, 0, .names = kConvIndex},
    {"POST RECIRC",  &kSpace, "Mix",      eStoreConv, 3, 0, 127, 0, .show = show_percent},
    {"PHASE",                    &kSpace, "Phase fix", eStoreConv, 28, 0, 1, 0, .names = kOnOff},
    IR(0, "RESPONSE 1"), IR(1, "RESPONSE 2"), IR(2, "RESPONSE 3"), IR(3, "RESPONSE 4"),
};

static const tItem kPlaying[] = {
    {"MACROS",   &kOut,   "i",          eStoreMacro, 1, 0, 127, 0, .show = show_percent, .name = macro_1},
    {"MACROS",   &kOut,   "ii",         eStoreMacro, 2, 0, 127, 0, .show = show_percent, .name = macro_2},
    {"MACROS",   &kOut,   "iii",        eStoreMacro, 3, 0, 127, 0, .show = show_percent, .name = macro_3},
    {"MACROS",   &kOut,   "iv",         eStoreMacro, 4, 0, 127, 0, .show = show_percent, .name = macro_4},
    {"MACROS",   &kOut,   "v",          eStoreMacro, 5, 0, 127, 0, .show = show_percent, .name = macro_5},
    {"MACROS",   &kOut,   "vi",         eStoreMacro, 6, 0, 127, 0, .show = show_percent, .name = macro_6},
    {"VOICES",   &kPlay,  "Polyphony",  eStoreMat, 39, 1, 16, 8, .show = show_voices},
    {"VOICES",   &kPlay,  "More voices", eStoreMat, 11, 0, 1, 0, .names = kOnOff},
    {"VOICES",   &kPlay,  "More speed", eStoreMat, 5, 0, 1, 0, .names = kOnOff},
    {"VOICES",   &kPlay,  "Priority",   eStoreMat, 6, 0, 6, 0, .names = kPrio},
    {"MONO",     &kPlay,  "Mono",       eStoreCh1, 9, 0, 127, 0, .names = kOnOff},
    {"MONO",     &kPlay,  "Function",   eStoreMat, 46, 0, 8, 0, .names = kMono},
    {"MONO",     &kPlay,  "Interval",   eStoreMat, 48, 0, 96, 0, .show = show_bend},
    {"AUDIO IN", &kIn,    "Level",      eStoreCh1, 19, 0, 127, 0, .show = show_percent},
    {"TUNING",   &kColumn, "Octave",    eStoreCh1, 8, 0, 4, 2, .names = kOctave, .values = kOctaveValues},
    {"TUNING",   &kColumn, "Transpose", eStoreMat, 44, 0, 127, 60, .show = show_transpose},
    {"TUNING",   &kColumn, "Fine",      eStoreCh1, 10, 4, 124, 64, .show = show_cents},
    {"TUNING",   &kColumn, "Scale",     eStoreGrid, 0, 0, 70, 0, .names = gGridNames, .values = gGridValues},
    {"TUNING",   &kColumn, "Stretch",   eStoreCh1, 65, 0, 127, 0, .show = show_percent},
    {"ROUNDING", &kColumn, "Rate",      eStoreCh1, 25, 0, 127, 0, .show = show_percent},
    {"ROUNDING", &kColumn, "When",      eStoreMat, 10, 0, 3, 0, .names = kRound},
    {"ROUNDING", &kColumn, "At start",  eStoreCh1, 28, 0, 127, 0, .names = kOnOff},
    {"PEDAL 1",  &kSpace,  "Moves",     eStoreMat, 52, 0, 127, 64, .show = show_controller},
    {"PEDAL 1",  &kSpace,  "From",      eStoreCh1, 76, 0, 127, 0, .show = show_percent},
    {"PEDAL 1",  &kSpace,  "To",        eStoreCh1, 77, 0, 127, 127, .show = show_percent},
    {"PEDAL 2",  &kSpace,  "Moves",     eStoreMat, 53, 0, 127, 66, .show = show_controller},
    {"PEDAL 2",  &kSpace,  "From",      eStoreCh1, 78, 0, 127, 0, .show = show_percent},
    {"PEDAL 2",  &kSpace,  "To",        eStoreCh1, 79, 0, 127, 127, .show = show_percent},
    {"OCTAVE PEDAL", &kSpace, "Shift",  eStoreMat, 54, 0, 127, 48, .show = show_transpose},
    {"OCTAVE PEDAL", &kSpace, "Works as", eStoreMat, 7, 0, 2, 0, .names = kPedalMode},
};

static const tItem kMidi[] = {
    {"NOTES SENT",      &kPlay,   "Bend range", eStoreMat, 40, 1, 127, 96, .show = show_bend},
    {"NOTES SENT",      &kPlay,   "Y sends",    eStoreMat, 41, 0, 127, 74, .show = show_front_back},
    {"NOTES SENT",      &kPlay,   "Z sends",    eStoreMat, 42, 0, 127, 127, .show = show_pressure},
    {"NOTES SENT",      &kPlay,   "Velocity",   eStoreMat, 2, 0, 4, 0, .names = kNoteMode},
    {"NOTES SENT",      &kPlay,   "Program",    eStoreMat, 35, 0, 127, 0, .show = show_level},
    {"KEYS PLAY",       &kSpace,  "Sound",      eStoreMat, 36, 0, 1, 1, .names = kOnOff, .bit = 0x02},
    {"KEYS PLAY",       &kSpace,  "MIDI out",   eStoreMat, 36, 0, 1, 1, .names = kOnOff, .bit = 0x01},
    {"KEYS PLAY",       &kSpace,  "CVC",        eStoreMat, 36, 0, 1, 1, .names = kOnOff, .bit = 0x04},
    {"MIDI IN PLAYS",   &kSpace,  "Sound",      eStoreMat, 36, 0, 1, 1, .names = kOnOff, .bit = 0x10},
    {"MIDI IN PLAYS",   &kSpace,  "MIDI out",   eStoreMat, 36, 0, 1, 1, .names = kOnOff, .bit = 0x08},
    {"MIDI IN PLAYS",   &kSpace,  "CVC",        eStoreMat, 36, 0, 1, 1, .names = kOnOff, .bit = 0x20},
    {"SPLIT",           &kColumn, "Mode",       eStoreMat, 1, 0, 6, 0, .names = kSplit},
    {"SPLIT",           &kColumn, "At",         eStoreMat, 45, 0, 127, 60, .show = show_note},
    {"SURFACE",         &kColumn, "Touch area", eStoreMat, 60, 0, 108, 0, .show = show_touch_area},
    {"SURFACE",         &kColumn, "Reversed",   eStoreMat, 9, 0, 1, 0, .names = kOnOff},
    {"NEXT PRESET KEEPS", &kIn,   "Surface",    eStoreMat, 56, 0, 1, 0, .names = kOnOff},
    {"NEXT PRESET KEEPS", &kIn,   "Pedals",     eStoreMat, 57, 0, 1, 0, .names = kOnOff},
    {"NEXT PRESET KEEPS", &kIn,   "MIDI",       eStoreMat, 58, 0, 1, 0, .names = kOnOff},
    {"CONTROL VOLTAGES", &kOut,   "Range",      eStoreMat, 63, 0, 7, 0, .names = kCvcRange, .bit = 0x07},
    {"CONTROL VOLTAGES", &kOut,   "Z squared",  eStoreMat, 63, 0, 1, 0, .names = kOnOff, .bit = 0x08},
    {"CONTROL VOLTAGES", &kOut,   "Layer",      eStoreMat, 63, 0, 1, 0, .names = kOnOff, .bit = 0x10},
    {"CONTROL VOLTAGES", &kOut,   "Voices",     eStoreMat, 63, 0, 3, 0, .names = kCvcBase, .bit = 0x60},
};

#define PEAK(n, title) \
    {title, &kOut, "Frequency", eStoreBiqSin, 9 + (n),  0, 127, 0, .show = show_peak_hz, .perBank = eForStream, .banks = BIQ | SINE}, \
    {title, &kOut, "Width",     eStoreBiqSin, 12 + (n), 0, 100, 50, .show = show_to_2, .perBank = eForStream, .banks = BIQ | SINE}, \
    {title, &kOut, "Level",     eStoreBiqSin, 15 + (n), 0, 100, 50, .show = show_peak_level, .perBank = eForStream, .banks = BIQ | SINE}

#define COLUMN(store, id, last, list, label, set) \
    {"COLUMNS", &kColumn, label, store, id, 0, last, 0, .names = list, .perBank = eForStream, .banks = set}

static const tItem kBank[] = {
    {"BANK",    &kPlay,   "Shown",        eOwnBank,  0,  0, 2, 0, .names = kBanks, .banks = ~0u},
    {"BANK",    &kPlay,   "Type",         eStoreMat, 91, 0, 9, 0, .names = kBankAType, .values = kBankAValues, .banks = ~0u, .shown = on_a},
    {"BANK",    &kPlay,   "Type",         eStoreMat, 92, 0, 10, 0, .names = kBankType, .banks = ~0u, .shown = on_b},
    {"BANK",    &kPlay,   "Type",         eStoreMat, 93, 0, 7, 0, .names = kBankCType, .values = kBankCValues, .banks = ~0u, .shown = on_c},
    {"BANK",    &kPlay,   "Modes",        eStoreMat, 70, 0, 6, 5, .names = kModes, .perBank = eForPair, .idB = 71, .banks = BIQ | GRAPH | MOUTH},
    {"BANK",    &kPlay,   "Spectra",      eStoreMat, 64, 0, 37, 0, .names = kSpectra, .perBank = eForPair, .idB = 65, .banks = HARMAN | MODMAN},
    {"BANK",    &kPlay,   "Analyses",     eStoreMat, 64, 0, 4, 0, .names = kAdditiveSet, .perBank = eForPair, .idB = 65, .banks = ADDITIVE},
    {"BANK",    &kPlay,   "Wave",         eStoreMat, 99, 0, 3, 1, .names = kWave, .perBank = eForPair, .idB = 98, .banks = WAVE},
    {"BANK",    &kPlay,   "Deflate",      eStoreMat, 99, 0, 7, 1, .show = show_level, .perBank = eForPair, .idB = 98, .banks = BIQ | GRAPH | MOUTH | MODMAN},
    {"BANK",    &kPlay,   "Headroom",     eStoreMat, 97, 0, 1, 0, .names = kHeadroom, .perBank = eForPair, .idB = 96, .banks = BIQ | SINE},
    {"DELAY MEMORY", &kSpace, "Longest",  eStoreMat, 105, 0, 9, 4, .show = show_time, .banks = VDELAY | SDELAY | MDELAY | FDELAY | HARMAN | MODMAN | WAVE},
    {"DELAY MEMORY", &kSpace, "Smoothing", eStoreMat, 108, 0, 1, 0, .names = kOnOffTurned, .banks = VDELAY | SDELAY | MDELAY | FDELAY | HARMAN | MODMAN | WAVE},
    {"GRAPHS",  &kOut,    "1st moves",    eStoreMat, 97, 0, 1, 0, .names = kGraph1Does, .perBank = eForPair, .idB = 96, .banks = GRAPH},
    {"GRAPHS",  &kOut,    "2nd moves",    eStoreMat, 95, 0, 2, 0, .names = kGraph2Does, .perBank = eForPair, .idB = 94, .banks = GRAPH},
    {"COLUMNS", &kColumn, "8 moves",      eStoreMat, 95, 0, 1, 0, .names = kWaveColumn, .perBank = eForPair, .idB = 94, .banks = WAVE},
    {"COLUMNS", &kColumn, "3 moves",      eStoreMat, 97, 0, 2, 0, .names = kSpacing3, .perBank = eForPair, .idB = 96, .banks = MODMAN},
    {"COLUMNS", &kColumn, "5 moves",      eStoreMat, 95, 0, 1, 0, .names = kSpacing, .perBank = eForPair, .idB = 94, .banks = MODMAN},
    {"COLUMNS", &kColumn, "3 moves",      eStoreMat, 95, 0, 1, 0, .names = kSpacing, .perBank = eForPair, .idB = 94, .banks = ADDITIVE},
    {"COLUMNS", &kColumn, "5 moves",      eStoreMat, 97, 0, 3, 0, .names = kAdditive5, .perBank = eForPair, .idB = 96, .banks = ADDITIVE},
    {"MODES",   &kShape,  "Spacing",      eStoreBiqSin, 1, 0, 100, 0, .show = show_to_2, .perBank = eForStream, .banks = BIQ | SINE},
    {"MODES",   &kShape,  "Curved",       eStoreBiqSin, 2, 0, 100, 0, .show = show_to_2, .perBank = eForStream, .banks = BIQ | SINE},
    {"MODES",   &kShape,  "Width",        eStoreBiqSin, 3, 0, 100, 0, .show = show_to_2, .perBank = eForStream, .banks = BIQ | SINE},
    {"MODES",   &kShape,  "Even / odd",   eStoreBiqSin, 4, 0, 100, 50, .show = show_ratio, .perBank = eForStream, .banks = BIQ | SINE},
    {"FOCUS",   &kSpace,  "Centre",       eStoreBiqSin, 5, 0, 100, 0, .show = show_centre, .perBank = eForStream, .banks = BIQ | SINE},
    {"FOCUS",   &kSpace,  "Width spread", eStoreBiqSin, 6, 0, 100, 0, .show = show_to_1, .perBank = eForStream, .banks = BIQ | SINE, .name = spread_name},
    {"FOCUS",   &kSpace,  "Curved",       eStoreBiqSin, 7, 0, 100, 0, .show = show_to_1, .perBank = eForStream, .banks = BIQ | SINE, .name = spread_2_name},
    {"FOCUS",   &kSpace,  "Level fall",   eStoreBiqSin, 8, 0, 100, 0, .show = show_to_5, .perBank = eForStream, .banks = BIQ | SINE},
    {"FOCUS",   &kSpace,  "Falls per",    eStoreMat, 95, 0, 1, 0, .names = kPerOctave, .perBank = eForPair, .idB = 94, .banks = BIQ | SINE},
    PEAK(0, "PEAK 1"), PEAK(1, "PEAK 2"), PEAK(2, "PEAK 3"),
    COLUMN(eStoreBiqSin, 18, 17, kBiqColumn, "3 moves", BIQ | SINE), COLUMN(eStoreBiqSin, 19, 17, kBiqColumn, "4 moves", BIQ | SINE),
    COLUMN(eStoreBiqSin, 20, 17, kBiqColumn, "5 moves", BIQ | SINE), COLUMN(eStoreBiqSin, 21, 17, kBiqColumn, "6 moves", BIQ | SINE),
    COLUMN(eStoreBiqSin, 22, 17, kBiqColumn, "7 moves", BIQ | SINE), COLUMN(eStoreBiqSin, 23, 17, kBiqColumn, "8 moves", BIQ | SINE),
    {"SPRING",  &kShape,  "Anchor",       eStoreKinetic, 1, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"SPRING",  &kShape,  "Strength",     eStoreKinetic, 2, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"SPRING",  &kShape,  "Linearity",    eStoreKinetic, 17, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"WEIGHT",  &kSpace,  "Mass",         eStoreKinetic, 3, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"WEIGHT",  &kSpace,  "Gravity",      eStoreKinetic, 4, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"CONTAINER", &kOut,  "Height",       eStoreKinetic, 5, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"CONTAINER", &kOut,  "Bounce",       eStoreKinetic, 7, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"CONTAINER", &kOut,  "Padding",      eStoreKinetic, 8, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"FRICTION", &kIn,    "Viscosity",    eStoreKinetic, 6, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"FRICTION", &kIn,    "V linearity",  eStoreKinetic, 18, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"FRICTION", &kIn,    "Slipping",     eStoreKinetic, 9, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"FRICTION", &kIn,    "Quit speed",   eStoreKinetic, 10, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    {"PITCH TRIM", &kPlay, "Note",        eStoreKinetic, 19, 0, 127, 60, .show = show_note, .perBank = eForStream, .banks = KINETIC},
    {"PITCH TRIM", &kPlay, "Cents",       eStoreKinetic, 20, 0, 127, 0, .show = show_level, .perBank = eForStream, .banks = KINETIC},
    COLUMN(eStoreKinetic, 13, 10, kKineticColumn, "5 moves", KINETIC), COLUMN(eStoreKinetic, 14, 10, kKineticColumn, "6 moves", KINETIC),
    COLUMN(eStoreKinetic, 15, 10, kKineticColumn, "7 moves", KINETIC), COLUMN(eStoreKinetic, 16, 10, kKineticColumn, "8 moves", KINETIC),
};
/* *INDENT-ON* */

static const struct {
    uint32_t      page;
    const char *  title;
    const tItem * items;
    uint32_t      count;
}                    kPages[] = {
    {PAGE_MASTER,    "MASTER",    kMaster,    COUNT(kMaster)   },
    {PAGE_CONVOLVER, "CONVOLVER", kConvolver, COUNT(kConvolver)},
    {PAGE_PLAYING,   "PLAYING",   kPlaying,   COUNT(kPlaying)  },
    {PAGE_MIDI,      "MIDI",      kMidi,      COUNT(kMidi)     },
    {PAGE_BANKS,     "BANKS",     kBank,      COUNT(kBank)     },
};

// ---------------------------------------------------------------------------------------------------------------
// Each page's controls, written again when what it shows changes (notes §5)

static tPanelPage *  gPages;
static tPanelControl gControls[COUNT(kPages)][PAGE_CONTROLS];
static tPanelSection gSections[COUNT(kPages)][PAGE_SECTIONS];
static uint32_t      gShape[COUNT(kPages)];        // which controls are there, as a number
static const tItem * gItem[MAX_ITEMS];             // by id - HAKEN_PAGES_FIRST_ID

static uint32_t first_item(uint32_t p) {
    uint32_t n = 0;

    for (uint32_t i = 0; i < p; i++) {
        n += kPages[i].count;
    }

    return n;
}

static const tItem * item_of(uint32_t id) {
    return haken_pages_owns(id) ? gItem[id - HAKEN_PAGES_FIRST_ID] : NULL;
}

bool haken_pages_owns(uint32_t id) {
    return (id >= HAKEN_PAGES_FIRST_ID) && ((id - HAKEN_PAGES_FIRST_ID) < MAX_ITEMS) && (gItem[id - HAKEN_PAGES_FIRST_ID] != NULL);
}

static bool is_shown(const tItem * t) {
    return ((t->banks == 0) || ((t->banks & bank_bit()) != 0)) && ((t->shown == NULL) || t->shown());
}

static uint8_t id_of(const tItem * t) {
    if ((t->perBank == eForPair) && (gBank > 0)) {
        return t->idB;
    }
    return (uint8_t)(t->id + (((t->perBank == eForStream) && (gBank == 1)) ? BANK_B_STREAM : 0));
}

static int shift_of(uint8_t bits) {
    int n = 0;

    while ((bits != 0) && !(bits & 1)) {
        bits >>= 1;
        n++;
    }
    return n;
}

static bool is_switch_cc(const tItem * t) {   // a switch that is a whole controller: 0 or 127
    return (t->names == kOnOff) && (t->hi == 127);
}

static int steps_of(const tItem * t) {
    return is_switch_cc(t) ? 1 : (t->hi - t->lo);
}

static int step_now(const tItem * t) {         // where the sound has it
    int value = (t->store == eOwnBank) ? gBank : he_get((tHakenStore)t->store, id_of(t));

    if (t->bit != 0) {
        value = (value & t->bit) >> shift_of(t->bit);
    }

    if (is_switch_cc(t)) {
        return (value >= 64) ? 1 : 0;
    }

    if (t->values != NULL) {                    // the nearest, for a pedal half way
        int best = 0;

        for (int i = 0; i <= steps_of(t); i++) {
            best = (abs(t->values[i] - value) < abs(t->values[best] - value)) ? i : best;
        }

        return best;
    }
    value -= t->lo;
    return (value < 0) ? 0 : ((value > steps_of(t)) ? steps_of(t) : value);
}

static int value_of_step(const tItem * t, int step) {
    if (is_switch_cc(t)) {
        return (step > 0) ? 127 : 0;
    }
    return (t->values != NULL) ? t->values[step] : (t->lo + step);
}

static uint32_t shape_of(uint32_t p) {
    uint32_t n = 2166136261u;

    for (uint32_t i = 0; i < kPages[p].count; i++) {
        const tItem * t = &kPages[p].items[i];

        n = (n ^ (is_shown(t) ? (i + 1) : 0)) * 16777619u;
    }

    return n;
}

static void write_page(uint32_t p) {
    uint32_t     controls = 0, sections = 0;
    const char * open = NULL;
    tPanelPage * page = &gPages[kPages[p].page];

    for (uint32_t i = 0; i < kPages[p].count; i++) {
        const tItem * t     = &kPages[p].items[i];
        int           steps = steps_of(t);

        if (!is_shown(t) || (controls >= PAGE_CONTROLS)) {
            continue;
        }

        if (((open == NULL) || (strcmp(open, t->section) != 0)) && (sections < PAGE_SECTIONS)) {
            gSections[p][sections++] = (tPanelSection){
                t->section, *t->colour, &gControls[p][controls], 0, NULL
            };
            open                     = t->section;
        }
        gControls[p][controls] = (tPanelControl){
            HAKEN_PAGES_FIRST_ID + first_item(p) + i, t->label, (t->names != NULL) ? ePanelChoice : ePanelDial, steps, t->names,
            (is_switch_cc(t) || (t->bit != 0) || (t->values != NULL)) ? ((double)t->initial / steps) : ((double)(t->initial - t->lo) / steps)
        };
        controls++;
        gSections[p][sections - 1].count++;
    }

    page->sections = gSections[p];
    page->count    = sections;
}

static void follow(uint32_t p) {               // labels and values
    tPanelPage * page = &gPages[kPages[p].page];

    for (uint32_t s = 0; s < page->count; s++) {
        for (uint32_t c = 0; c < page->sections[s].count; c++) {
            tPanelControl * control = &gControls[p][(page->sections[s].controls - gControls[p]) + c];
            const tItem *   t       = item_of(control->id);

            control->label = (t->name != NULL) ? t->name() : t->label;
            panel_set_value(control->id, (double)step_now(t) / control->steps);
        }
    }
}

static void draw_page(tRectangle area) {
    he_draw_undo(area);
}

static void release_page(tCoord at) {
    (void)he_button_release(at);
}

static void check_help(void) {   // notes §6: a test aid
    for (uint32_t p = 0; (p < COUNT(kPages)) && (getenv("OSMOSER_HAKEN_TEST") != NULL); p++) {
        for (uint32_t i = 0; i < kPages[p].count; i++) {
            if (help_control(kPages[p].items[i].section, kPages[p].items[i].label) == NULL) {
                fprintf(stderr, "Osmoser: no help for %s %s\n", kPages[p].items[i].section, kPages[p].items[i].label);
            }
        }
    }
}

void haken_pages_init(tPanelPage * pages) {
    gPages = pages;
    check_help();
    build_grids();

    for (uint32_t p = 0; p < COUNT(kPages); p++) {
        for (uint32_t i = 0; i < kPages[p].count; i++) {
            gItem[first_item(p) + i] = &kPages[p].items[i];
        }

        pages[kPages[p].page] = (tPanelPage){
            kPages[p].title, NULL, 0, draw_page, he_button_press, NULL, release_page, NULL
        };
    }

    haken_pages_tick();
}

void haken_pages_tick(void) {
    if (panel_dragging() || gContextMenu.active) {   // a control held is not to move under the hand
        return;
    }
    name_reci_dials();

    for (uint32_t p = 0; p < COUNT(kPages); p++) {
        uint32_t shape = shape_of(p);

        if (shape != gShape[p]) {
            gShape[p] = shape;
            write_page(p);
            synthlib_request_redraw();
        }
        follow(p);
    }
}

void haken_pages_show_bank(int bank) {
    gBank = bank;
    haken_pages_tick();
    panel_show(HAKEN_EDITOR_MODE, PAGE_BANKS);
}

void haken_pages_changed(uint32_t id, double normalized) {
    const tItem * t     = item_of(id);

    if (t == NULL) {
        return;
    }
    int           value = value_of_step(t, (int)lround(normalized * steps_of(t)));

    if (t->store == eOwnBank) {
        gBank = value;
        return;
    }

    if (!he_have_view()) {          // nothing read yet: there is nothing to change
        return;
    }

    if (t->bit != 0) {
        value = (he_get((tHakenStore)t->store, id_of(t)) & (uint8_t) ~t->bit) | (value << shift_of(t->bit));
    }
    he_set((tHakenStore)t->store, id_of(t), (uint8_t)value);
}

bool haken_pages_text(uint32_t id, double normalized, char * out, size_t size) {
    const tItem * t    = item_of(id);

    if (t == NULL) {
        return false;
    }
    int           step = (int)lround(normalized * steps_of(t));

    if (!he_have_view() && (t->store != eOwnBank)) {
        snprintf(out, size, "-");
        return true;
    }

    if (t->names != NULL) {
        snprintf(out, size, "%s", t->names[step]);
    } else {
        t->show(value_of_step(t, step), out, size);
    }
    return true;
}
