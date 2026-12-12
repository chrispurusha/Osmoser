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
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#include "subtractive.h"
#include "hakenProtocol.h"
#include "hakenMidi.h"
#include "synthlibDefs.h"
#include "alertDialog.h"

#define COUNT(a)    (sizeof(a) / sizeof((a)[0]))

static bool structural(uint32_t id);
static void paced_cell(tHakenMessage * m, uint8_t row, uint8_t column, uint8_t value, double pauseMs);
static int index_of(const uint8_t * ids, uint32_t count, uint8_t id);              // notes §27
static void structural_pokes(tHakenMessage * m);

// notes §1: which bank, formula and macro each part of the layout uses
#define BANK_FILTER     (1)           // Osc/Filter bank; the oscillators are WaveBanks A and B
#define BANK_OSC3       (2)           // notes §45
#define BANK_FILTER2    (3)           // notes §47
#define VOICES_MAX      (5)           // a WaveBank's F1..F5

// notes §44: formulas are roles, numbered when the layout is made from the blocks that are on
enum {
    kBlockUnison    = 1 << 0,
    kBlockLfo       = 1 << 1,
    kBlockCutoffMod = 1 << 2,
    kBlockDelay     = 1 << 3,
    kBlockOsc2      = 1 << 4,
    kBlockOsc3      = 1 << 5,
    kBlockFilter2   = 1 << 6,
    kBlockF2Series  = 1 << 7,        // with kBlockFilter2: series, else parallel
    kBlockAll       = (1 << 8) - 1,
};

enum {
    R_OSC1_PITCH,
    R_OSC2_PITCH,
    R_OSC1_SHAPE,
    R_OSC2_SHAPE,
    R_OSC1_LEVEL,
    R_OSC2_LEVEL,
    R_CUTOFF,
    R_BANDWIDTH,
    R_NOISE_LEVEL,
    R_CUTOFF_SQUARED,
    R_AMP_ATTACK_RATE,
    R_AMP_DECAY_RATE,
    R_AMP_DECAY_START,
    R_AMP_ATTACK,
    R_AMP,
    R_FLT_ATTACK_RATE,
    R_FLT_DECAY_RATE,
    R_FLT_DECAY_START,
    R_FLT_ATTACK,
    R_FLT_ENV,
    R_AMP_GATE,
    R_AMP_ENDED,
    R_FLT_ENDED,
    R_FLT_GATE,
    R_DETUNE_FIRST,
    R_DETUNE_4,
    R_DETUNE_5,
    R_DETUNE_6,
    R_Y_CUTOFF,
    R_Z_CUTOFF,
    R_VIB_RATE,
    R_VIB_Y,
    R_VIBRATO,
    R_DELAY_TIME,
    R_DELAY_FEEDBACK,
    R_DELAY_MIX,
    R_KEY_PITCH,
    R_KEY_TRACK,
    R_LFO_CUTOFF,
    R_LFO_PW,
    R_OSC3_PITCH,
    R_OSC3_SHAPE,
    R_OSC3_LEVEL,
    R_CUTOFF2,
    kRoleCount
};

_Static_assert(kRoleCount <= 44, "every role needs a formula slot of its own (notes 44)");

static const uint8_t kRoleBlocks[kRoleCount] = {   // 0: always; several bits: needs them all
    0,
    kBlockOsc2,
    0,
    kBlockOsc2,
    0,
    kBlockOsc2,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    kBlockUnison,
    kBlockUnison,
    kBlockUnison,
    kBlockUnison,
    kBlockCutoffMod,
    kBlockCutoffMod,
    kBlockLfo,
    kBlockLfo,
    kBlockLfo,
    kBlockDelay,
    kBlockDelay,
    kBlockDelay,
    kBlockCutoffMod,
    kBlockCutoffMod,
    kBlockLfo | kBlockCutoffMod,
    kBlockLfo,
    kBlockOsc3,
    kBlockOsc3,
    kBlockOsc3,
    kBlockFilter2,
};

#define FORM_OSC3_PITCH    (gForm[R_OSC3_PITCH])       // notes §45: oscillator 3, an Osc/Filter bank
#define FORM_OSC3_SHAPE    (gForm[R_OSC3_SHAPE])
#define FORM_OSC3_LEVEL    (gForm[R_OSC3_LEVEL])
#define FORM_CUTOFF2       (gForm[R_CUTOFF2])       // notes §47: filter 2

static uint8_t       gForm[kRoleCount];    // 0: not in this layout
static uint32_t      gMask    = kBlockAll; // the blocks of the layout gForm describes
static bool          gLaidOut = false;

#define FORM_OSC1_PITCH           (gForm[R_OSC1_PITCH])      // A
#define FORM_OSC2_PITCH           (gForm[R_OSC2_PITCH])      // B
#define FORM_OSC1_SHAPE           (gForm[R_OSC1_SHAPE])      // C: pulse width, the WaveBank's D column
#define FORM_OSC2_SHAPE           (gForm[R_OSC2_SHAPE])      // D
#define FORM_OSC1_LEVEL           (gForm[R_OSC1_LEVEL])      // E: the WaveBank's A column
#define FORM_OSC2_LEVEL           (gForm[R_OSC2_LEVEL])      // F
#define FORM_CUTOFF               (gForm[R_CUTOFF])          // G
#define FORM_BANDWIDTH            (gForm[R_BANDWIDTH])       // H
#define FORM_NOISE_LEVEL          (gForm[R_NOISE_LEVEL])     // E'
#define FORM_CUTOFF_SQUARED       (gForm[R_CUTOFF_SQUARED])  // F': macro i squared, notes §2
#define FORM_AMP_ATTACK_RATE      (gForm[R_AMP_ATTACK_RATE]) // I: SG1 frequency
#define FORM_AMP_DECAY_RATE       (gForm[R_AMP_DECAY_RATE])  // J: SG2 frequency
#define FORM_AMP_DECAY_START      (gForm[R_AMP_DECAY_START]) // C': SG2's trigger, notes §29
#define FORM_AMP_ATTACK           (gForm[R_AMP_ATTACK])      // M: SG1 ramp up x gate
#define FORM_AMP                  (gForm[R_AMP])             // N: the amplifier, its persistence the release
#define FORM_FLT_ATTACK_RATE      (gForm[R_FLT_ATTACK_RATE]) // O: SG3 frequency
#define FORM_FLT_DECAY_RATE       (gForm[R_FLT_DECAY_RATE])  // P: SG4 frequency
#define FORM_FLT_DECAY_START      (gForm[R_FLT_DECAY_START]) // D': SG4's trigger
#define FORM_FLT_ATTACK           (gForm[R_FLT_ATTACK])      // R: SG3 ramp up x10 x gate
#define FORM_FLT_ENV              (gForm[R_FLT_ENV])         // S: the filter envelope in kHz, added to the cutoff
#define FORM_AMP_GATE             (gForm[R_AMP_GATE])        // T: the gate, its persistence the amp release
#define FORM_AMP_ENDED            (gForm[R_AMP_ENDED])       // V: SG1 pulse at end
#define FORM_FLT_ENDED            (gForm[R_FLT_ENDED])       // A': SG3 pulse at end
#define FORM_FLT_GATE             (gForm[R_FLT_GATE])        // B': the gate
#define FORM_DETUNE_FIRST         (gForm[R_DETUNE_FIRST])    // G'..J': voices 2..5's pitch multipliers, notes §24
#define FORM_Y_CUTOFF             (gForm[R_Y_CUTOFF])        // K': 3 x macro x Y, notes §30
#define FORM_Z_CUTOFF             (gForm[R_Z_CUTOFF])        // L': 3 x macro x Z^2 + K' + 1, the cutoff column's Multiply row (notes §39)
#define FORM_VIB_RATE             (gForm[R_VIB_RATE])        // N': SG5's frequency, notes §31
#define FORM_VIB_Y                (gForm[R_VIB_Y])           // P': SG5 sine x Y x depth
#define FORM_VIBRATO              (gForm[R_VIBRATO])         // Q': SG5 x depth + P' + 1, the oscillators' Multiply row (notes §39)
#define FORM_DELAY_TIME           (gForm[R_DELAY_TIME])      // R': the delay's D column, notes §33
#define FORM_DELAY_FEEDBACK       (gForm[R_DELAY_FEEDBACK])  // S'
#define FORM_DELAY_MIX            (gForm[R_DELAY_MIX])       // T'
#define FORM_KEY_PITCH            (gForm[R_KEY_PITCH])       // L: the key's pitch in kHz, no transpose, notes §35
#define FORM_KEY_TRACK            (gForm[R_KEY_TRACK])       // Q: (L / 0.26 kHz) ^ m33
#define FORM_LFO_CUTOFF           (gForm[R_LFO_CUTOFF])      // U: SG5 x m31, into K', notes §36
#define FORM_LFO_PW               (gForm[R_LFO_PW])          // U': SG5 x m32, into C and D

// notes §25: i..vi are the Osmose's own knobs
#define MACRO_CUTOFF              (1)  // i: cube root of cutoff / 10 kHz
#define MACRO_RESONANCE           (2)  // ii
#define MACRO_FLT_AMOUNT          (3)  // iii: the filter envelope's amount
#define MACRO_AMP_RELEASE         (4)  // iv: blends the amp release's persistence 0..100, notes §40
#define MACRO_OSC1_LEVEL          (5)  // v
#define MACRO_OSC2_LEVEL          (11) // notes §56: panel only - vi is the mod slider's
#define MACRO_MOD                 (6)  // vi: Mod, the cutoff offset the Osmose's mod slider can drive
#define MAT_POKE_PEDAL2           (53) // idPedal2: the controller pedal 2 / the mod slider drives
#define CC_MACRO_VI               (17) // notes §56: macro vi's cc
#define MACRO_OSC1_SHAPE          (7)  // m7
#define MACRO_OSC2_SHAPE          (8)
#define MACRO_NOISE_LEVEL         (9)
#define MACRO_AMP_ATTACK          (13) // a rate over RATE_MAX_HZ
#define MACRO_AMP_DECAY           (14)
#define MACRO_AMP_DECAY_DEPTH     (15) // 1 - sustain
#define MACRO_AMP_UNUSED          (16) // was the sustain, before notes §16
#define MACRO_FLT_ATTACK          (17)
#define MACRO_FLT_DECAY           (18)
#define MACRO_FLT_DECAY_DEPTH     (19) // 1 - sustain
#define MACRO_VIB_RATE            (23) // rate / 10 Hz
#define MACRO_VIB_DEPTH           (24)
#define MACRO_VIB_Y               (25)
#define MACRO_CUTOFF_Y            (26)
#define MACRO_CUTOFF_Z            (27)
#define MACRO_DELAY_TIME          (28) // a fraction of DELAY_MAX_S, or of it at 120 BPM when synced
#define MACRO_DELAY_FEEDBACK      (29)
#define MACRO_DELAY_MIX           (30)
#define MACRO_LFO_CUTOFF          (31)
#define MACRO_LFO_PW              (32)
#define MACRO_KEY_TRACK           (33)
#define MACRO_DETUNE              (34)
#define MACRO_FLT_RELEASE         (35) // blends the filter release's persistence
#define MACRO_OSC3_RATIO          (36)
#define MACRO_OSC3_SHAPE          (37)
#define MACRO_OSC3_LEVEL          (38)
#define MACRO_F2_CUTOFF           (39) // 2^offset / 8, offset -3..+3 octaves from filter 1
#define MACRO_LAYOUT              (48) // notes §44: the block mask + 1, as a word over 0x2000
#define MACRO_OSC1_RATIO          (21) // 2^(transpose/12) / 4
#define MACRO_OSC2_RATIO          (22)

#define SG_AMP_ATTACK             (1)
#define SG_AMP_DECAY              (2)
#define SG_FLT_ATTACK             (3)
#define SG_FLT_DECAY              (4)
#define SG_VIBRATO                (5)
#define HAKEN_SG_CONTINUOUS       (0)    // idSgTyp contCycle
#define VIB_RATE_MIN_HZ           (0.1)
#define VIB_RATE_MAX_HZ           (10.0) // W x10 x a macro of at most 1
#define VIB_DEPTH_HEIGHT          (6)    // +-0.06 at full depth, about a semitone
#define CUTOFF_MOD_MAX            (3.0)  // x(1 + 3) at full: two octaves
#define GLIDE_INTERP_MIN          (40)   // the instrument's default interpolation, notes §32
#define DELAY_TIME_SEL            (4)    // notes §33, §51: 50 ms x 2^4; 1.6 s starved the voices
#define DELAY_MAX_S               (0.8)
#define DELAY_MIN_S               (0.01)
#define DELAY_FEEDBACK_HEIGHT     (95)   // 0.95 at most
#define QUARTER_AT_120_S          (0.5)
#define KEY_TRACK_HEIGHT          (38)   // x10: 3.8, about 1 / 0.2616 kHz (middle C)
#define LFO_CUTOFF_HEIGHT         (75)   // the cutoff x(1 +- 0.75) at full
#define LFO_PW_HEIGHT             (45)   // the duty +-0.45 at full
#define GATE_INTERP               (4)    // notes §37: a little smoothing of the key's depth
#define AMP_INTERP                (4)    // notes §61: smooths the amplifier's 1 ms steps, the note-start click
#define SHAPE_SQUARE              (10)   // 1 then -1  // the MIDI clock ancillary value is 1.0 at 120 quarter notes a minute
#define TIME_MIN_S                (0.01) // notes §8: an SG at W x100 x a macro of at most 1 runs at 100 Hz at most
#define TIME_MAX_S                (10.0)
#define RATE_MAX_HZ               (100.0)
#define PERSIST_STEPS             (100)
#define RELEASE_PERSIST_MAX       (95) // notes §40: 100 never lets a note go

#define PERSIST_GAP_S             (0.04)
#define REWIRE_PAUSE_MS           (800.0)  // notes §27
#define MEND_CELL_PAUSE_MS        (300.0)  // notes §27
#define TEMPLATE_CELL_PAUSE_MS    (30.0)
#define BANK_PAUSE_MS             (500.0)  // notes §27: the bank types reallocate the delay memory
#define MAT_POKE_POLY             (39)
#define MAT_POKE_MONO_FUNC        (46)
#define MAT_POKE_EXPANDABLE       (11)     // idOkExpPoly
#define DEFAULT_POLYPHONY         (4)

#define CC_POST                   (18) // HakenMidi.h ch1 Post
#define CC_RECI_MIX               (24) // ReciMix
#define CC_PRE                    (26) // Pre
#define MAT_POKE_RECI_TYPE        (62) // idReciType
#define MAT_POKE_NO_RECIRC        (15) // idNoRecirc
#define CC_VOLUME                 (7)  // Vol: not in the configuration reply, so never read back

#define CUTOFF_MIN_HZ             (20.0)
#define CUTOFF_MAX_HZ             (10000.0) // notes §2: W x10 x a macro at most 1
#define OCTAVE_STEPS              (4)       // -2..+2
#define SEMI_STEPS                (24)      // -12..+12
#define PW_MAX                    (0.9)     // WaveBank duty: 0 is a square, 1 silent (User's Guide 6.8)
#define SLOPE_STEPS               (5)       // notes §54: 6, 12, 18, 24, 36, 48 dB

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
#define SG_FIRST            (2)           // wSg1; SG n is wSg1 + n - 1
#define SHAPE_RAMP_UP       (0)
#define SHAPE_RAMP_DOWN     (1)
#define SHAPE_PULSE_END     (3)
#define SHAPE_SINE          (11)          // -1..1
#define TRANS_LINEAR        (0)
#define ANC_MUL             (0)
#define ANC_ADD             (4)
#define ANC_SUB             (5)
#define ANC_DIV             (3)
#define ANC_TWO             (5)                                                                                   // a2p0
#define ANC_POW             (6)
#define OPT_ADD(f)    (uint8_t)(((f) != 0) ? ANC_ADD : ANC_MUL), (uint8_t)(((f) != 0) ? ANC_FORMULA(f) : ANC_ONE) // notes §44: + f, if in the layout
#define OPT_MUL(f)    ANC_MUL, (uint8_t)(((f) != 0) ? ANC_FORMULA(f) : ANC_ONE)                                   // aPow                                            // aDivide
#define ANC_CLOCK           (126)                                                                                 // aTimeCk: MIDI clock, 1.0 at 120 BPM
#define ANC_QUARTER         (1)                                                                                   // a0p25
#define ANC_HALF            (2)                                                                                   // a0p5
#define ANC_ONE             (3)                                                                                   // a1p0
#define FORM_W_TIMES_SUM    (1)                                                                                   // fWMul: W x (X + Y + Z)
#define TRANS_SQUARED       (2)                                                                                   // yzSquared
#define ANC_FORMULA(f)    (((f) <= 22) ? (10 + (f) - 1) : (32 + (f) - 23))                                        // aA..aV, aA_..aV_
#define ANC_MACRO(m)      (60 + (m) - 7)                                                                          // aM7..

#define MULT_0P1            (2)
#define MULT_1              (3)
#define MULT_10             (4)
#define MULT_100            (5)
#define HEIGHT_ONE          (100)      // 1.00 in 0.01 steps
#define HEIGHT_HALF         (50)
#define HEIGHT_MINUS_ONE    (128)      // notes §17: with NegW, 0 is -1.00; 128 stands for that 0 here
#define TRANS_KHZ           (1)
#define SCALE_MACRO         (1)
#define SCALE_DIV_POLY      (6)
#define BLEND_MACRO         (3)       // psMacro: blend primary to secondary by a macro       // wDivPoly: 1 / this DSP's polyphony
#define PITCH_ZERO          (12)      // notes §4: below every key; 48 semitones under middle C, x16

// notes §24: WaveBank waves (BankParam values)
static const char *const   kOscTypes[]           = {"SAW", "SQUARE", "TRIANGLE", "LECAINE"};
static const char *const   kOctaves[]            = {"-2", "-1", "0", "+1", "+2"};
static const char *const   kVoices[]             = {"1", "2", "3", "4", "5"};
static const char *const   kFilterTypes[]        = {"LP", "HP", "BP", "NOTCH", "LP SHELF", "HP SHELF", "LADDER", "DIODE LADDER"};
static const uint8_t       kFilterIds[]          = {
    kHakenFilLowPass, kHakenFilHighPass, kHakenFilBandPass, kHakenFilNotch, kHakenFilLowShelf, kHakenFilHighShelf
};
#define FILTER_LADDER    (6)   // LADDER; DIODE LADDER follows
static const char *const   kSlopes[]             = {"6 dB", "12 dB", "18 dB", "24 dB", "36 dB", "48 dB"};   // notes §54

static const char *const   kOffOn[]              = {"OFF", "ON"};

static const tPanelControl kOsc1[]               = {
    {kSubOsc1Type,   "Wave",   ePanelChoice, COUNT(kOscTypes) - 1, kOscTypes, 0.0},
    {kSubOsc1Shape,  "PW",     ePanelDial,                    100, NULL,      0.0},
    {kSubOsc1Octave, "Octave", ePanelChoice, OCTAVE_STEPS,         kOctaves,  0.5},
    {kSubOsc1Fine,   "Fine",   ePanelDial,                    100, NULL,      0.5},
    {kSubOsc1Voices, "Stack",  ePanelChoice, VOICES_MAX - 1,       kVoices,   0.0},
};

static const tPanelControl kOsc2[]               = {
    {kSubOsc2On,     "On",     ePanelChoice,                    1, kOffOn,    1.0},
    {kSubOsc2Type,   "Wave",   ePanelChoice, COUNT(kOscTypes) - 1, kOscTypes, 0.0},
    {kSubOsc2Shape,  "PW",     ePanelDial,                    100, NULL,      0.0},
    {kSubOsc2Octave, "Octave", ePanelChoice, OCTAVE_STEPS,         kOctaves,  0.5},
    {kSubOsc2Semi,   "Semi",   ePanelDial,   SEMI_STEPS,           NULL,      0.5},
    {kSubOsc2Fine,   "Fine",   ePanelDial,                    100, NULL,      0.5},
    {kSubOsc2Voices, "Stack",  ePanelChoice, VOICES_MAX - 1,       kVoices,   0.0},
};

static const char *const   kOsc3Types[]          = {"DSF", "INT DSF", "PWM"};   // notes §45
static const uint8_t       kOsc3TypeIds[]        = {kHakenOscDsf, kHakenOscIntDsf, kHakenOscPwm};

static const tPanelControl kOsc3[]               = {
    {kSubOsc3On,     "On",     ePanelChoice,                     1, kOffOn,      0.0},
    {kSubOsc3Type,   "Type",   ePanelChoice, COUNT(kOsc3Types) - 1, kOsc3Types,  0.5},
    {kSubOsc3Shape,  "Shape",  ePanelDial,                     100, NULL,        0.8},
    {kSubOsc3Octave, "Octave", ePanelChoice, OCTAVE_STEPS,          kOctaves,   0.25},
    {kSubOsc3Semi,   "Semi",   ePanelDial,   SEMI_STEPS,            NULL,        0.5},
    {kSubOsc3Fine,   "Fine",   ePanelDial,                     100, NULL,        0.5},
};

static const tPanelControl kUnison[]             = {
    {kSubUnisonOn, "On",     ePanelChoice,   1, kOffOn, 1.0},
    {kSubDetune,   "Detune", ePanelDial,   100, NULL,   0.3},
};

static const tPanelControl kMixer[]              = {
    {kSubMixOsc1,  "Osc 1", ePanelDial, 100, NULL, 0.8},
    {kSubMixOsc2,  "Osc 2", ePanelDial, 100, NULL, 0.0},
    {kSubMixOsc3,  "Osc 3", ePanelDial, 100, NULL, 0.5},
    {kSubMixNoise, "Noise", ePanelDial, 100, NULL, 0.0},
};

static const char *const   kModTargets[]         = {"CUTOFF", "ENV AMT"};   // notes §58

static const tPanelControl kFilter[]             = {
    {kSubFilterType,      "Type",      ePanelChoice, COUNT(kFilterTypes) - 1, kFilterTypes,       0.0},
    {kSubFilterSlope,     "Slope",     ePanelChoice, SLOPE_STEPS,             kSlopes,      3.0 / 5.0},
    {kSubFilterCutoff,    "Cutoff",    ePanelDial,                      1000, NULL,              0.75},
    {kSubFilterResonance, "Resonance", ePanelDial,                       100, NULL,               0.2},
    {kSubFltAmount,       "Env Amt",   ePanelDial,                       100, NULL,               0.0}, // also on ENV
    {kSubModCutoff,       "Mod (vi)",  ePanelDial,                       100, NULL,               0.0}, // notes §56, §58: knob vi / the mod slider
    {kSubModTarget,       "Mod To",    ePanelChoice,                       1, kModTargets,        0.0},
};

// notes §47
static const char *const   kF2Routings[]         = {"PARALLEL", "SERIES"};

static const tPanelControl kFilter2[]            = {
    {kSubFilter2On,      "On",      ePanelChoice,                       1, kOffOn,                                   0.0},
    {kSubFilter2Routing, "Routing", ePanelChoice,                       1, kF2Routings,                              1.0},
    {kSubFilter2Type,    "Type",    ePanelChoice, COUNT(kFilterTypes) - 1, kFilterTypes, 1.0 / (COUNT(kFilterTypes) - 1)},
    {kSubFilter2Slope,   "Slope",   ePanelChoice, SLOPE_STEPS,             kSlopes,                            1.0 / 5.0},
    {kSubFilter2Cutoff,  "Cutoff",  ePanelDial,                       120, NULL,                                     0.5},
};

// notes §7: the preset's own output controls on channel 1 (Overlay Guide §6.1.7), raw 0..127
// notes §21: polyphony 1 with a mono function (s_Mat_Poke idPoly 39, idMonoFunc 46)
static const char *const   kPlayModes[]          = {"POLY", "MONO"};
static const char *const   kMonoModes[]          = {"LEGATO", "RETRIG", "RETRIG LIFT"};
static const uint8_t       kMonoFuncIds[]        = {3, 4, 5}; // MonoLegatoT, MonoRetrigT, MonoRetrigTL: the most recent key
#define MONO_LOUDEST    (3)  // + 3: MonoLegatoTZ.. - the deepest key's Z, notes §43
static const char *const   kMonoPriorities[]     = {"LAST", "LOUDEST"};
// notes §42
static const char *const   kPolyphonies[]        = {"2", "3", "4", "6", "8"};   // notes §51: 8 measured whole
static const uint8_t       kPolyphonyIds[]       = {2, 3, 4, 6, 8};

static const tPanelControl kPlay[]               = {
    {kSubPlayMode,     "Mode",     ePanelChoice, COUNT(kPlayModes) - 1,   kPlayModes,            0.0},
    {kSubMonoMode,     "Mono",     ePanelChoice, COUNT(kMonoModes) - 1,   kMonoModes,            0.0},
    {kSubMonoPriority, "Priority", ePanelChoice,                       1, kMonoPriorities,       0.0},
    {kSubPolyphony,    "Voices",   ePanelChoice, COUNT(kPolyphonies) - 1, kPolyphonies,    2.0 / 5.0},
    {kSubGlide,        "Glide",    ePanelDial,                       100, NULL,                  0.0},
};

static const char *const   kLfoShapes[]          = {"SINE", "SQUARE"};
static const uint8_t       kLfoShapeIds[]        = {SHAPE_SINE, SHAPE_SQUARE};

static const tPanelControl kVibrato[]            = {
    {kSubLfoOn,         "On",         ePanelChoice,   1, kOffOn,      1.0},
    {kSubVibRate,       "Rate",       ePanelDial,   100, NULL,       0.89},   // 6.03 Hz (owner),
    {kSubLfoShape,      "Shape",      ePanelChoice,   1, kLfoShapes,  0.0},
    {kSubVibDepth,      "Vibrato",    ePanelDial,   100, NULL,        0.0},
    {kSubVibAftertouch, "Aftertouch", ePanelDial,   100, NULL,        0.2},
    {kSubLfoCutoff,     "Cutoff",     ePanelDial,   100, NULL,        0.0},
    {kSubLfoPw,         "PW",         ePanelDial,   100, NULL,        0.0},
};

static const tPanelControl kFilterMod[]          = {
    {kSubCutoffModOn,      "On",         ePanelChoice,   1, kOffOn, 1.0},
    {kSubCutoffAftertouch, "Aftertouch", ePanelDial,   100, NULL,   0.2},
    {kSubCutoffKeyDepth,   "Key Depth",  ePanelDial,   100, NULL,   0.2},
    {kSubKeyTrack,         "Key Track",  ePanelDial,   100, NULL,   0.5},
};

// notes §33: note values in quarter notes; OFF is free time
static const char *const   kDelaySyncs[]         = {"OFF", "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4."};   // 1/2 would pass 0.8 s below 150 BPM
static const double        kDelayBeats[]         = {0.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5};

static const tPanelControl kDelay[]              = {
    {kSubDelayOn,       "On",       ePanelChoice,                      1, kOffOn,      0.0},   // notes §52: off by default - the owner uses external effects,
    {kSubDelaySync,     "Sync",     ePanelChoice, COUNT(kDelaySyncs) - 1, kDelaySyncs, 0.0},
    {kSubDelayTime,     "Time",     ePanelDial,                     1000, NULL,        0.8},
    {kSubDelayFeedback, "Feedback", ePanelDial,                      100, NULL,        0.3},
    {kSubDelayMix,      "Mix",      ePanelDial,                      100, NULL,        0.0},
};

// notes §38: the recirculator's two reverbs; their six dials and the mix are channel 1 controls
static const char *const   kReverbTypes[]        = {"SHORT", "LONG"};
static const uint8_t       kReverbTypeIds[]      = {0, 6};   // R_shortRev, R_longRev

// R1 diffuse, R2 damping, R3 darkness, R4 decay, R5 pre-delay, R6 HPF (User's Guide 8.3.1)
static const uint8_t       kReverbDialCc[]       = {20, 21, 22, 23, 95, 96};
static const uint32_t      kReverbDialId[]       = {kSubReverbDiffuse, kSubReverbDamping, kSubReverbDarkness, kSubReverbDecay, kSubReverbPreDelay, kSubReverbHpf};

static const tPanelControl kReverb[]             = {
    {kSubReverbOn,       "On",        ePanelChoice,   1, kOffOn,                0.0}, // notes §52: the recirculator switched off (idNoRecirc)
    {kSubReverbType,     "Type",      ePanelChoice,   1, kReverbTypes,          0.0},
    {kSubReverbDecay,    "Decay",     ePanelDial,   127, NULL,         76.0 / 127.0},
    {kSubReverbDamping,  "Damping",   ePanelDial,   127, NULL,         47.0 / 127.0},
    {kSubReverbDarkness, "Darkness",  ePanelDial,   127, NULL,         10.0 / 127.0},
    {kSubReverbDiffuse,  "Diffuse",   ePanelDial,   127, NULL,         28.0 / 127.0},
    {kSubReverbPreDelay, "Pre-Delay", ePanelDial,   127, NULL,                  0.0},
    {kSubReverbHpf,      "HPF",       ePanelDial,   127, NULL,                  0.0},
    {kSubReverbMix,      "Mix",       ePanelDial,   127, NULL,                  0.0},
};

static const tPanelSection kFxSections[]         = {
    {"DELAY",  {0.55, 0.80, 0.85}, kDelay,  COUNT(kDelay) },
    {"REVERB", {0.55, 0.80, 0.85}, kReverb, COUNT(kReverb)},
};

static const tPanelSection kModSections[]        = {
    {"LFO",        {0.95, 0.75, 0.30}, kVibrato,   COUNT(kVibrato)  },
    {"CUTOFF MOD", {0.90, 0.55, 0.20}, kFilterMod, COUNT(kFilterMod)},
};

static const tPanelControl kOutput[]             = {
    {kSubPreGain,  "Pre",    ePanelDial, 127, NULL,  52.0 / 127.0},  // notes §7: about -18 dB on the owner's DAW, clean
    {kSubPostGain, "Post",   ePanelDial, 127, NULL, 100.0 / 127.0},  // notes §7: 127 distorted with high resonance
    {kSubVolume,   "Volume", ePanelDial, 127, NULL,           1.0},  // notes §19: last, as on every Alike
};

// notes §41: the attack and decay SG readings' shape
static const char *const   kCurves[]             = {"LINEAR", "GENTLE", "STEEP"};
static const uint8_t       kCurveIds[]           = {0, 6, 7};   // wRampUp, wGentleUp, wSteepUp

static const tPanelControl kAmpEnv[]             = {
    {kSubAmpAttack,  "Attack",  ePanelDial,                 1000, NULL,    0.05},
    {kSubAmpDecay,   "Decay",   ePanelDial,                 1000, NULL,     0.5},
    {kSubAmpSustain, "Sustain", ePanelDial,                  100, NULL,     0.7},
    {kSubAmpRelease, "Release", ePanelDial,   PERSIST_STEPS,      NULL,     0.3},
    {kSubAmpCurve,   "Curve",   ePanelChoice, COUNT(kCurves) - 1, kCurves,  0.0},
};

// notes §62: the drawings beside the envelopes' dials - attack to the top, decay to the sustain, held, release to nothing
static const tEnvStage     kAmpEnvStages[]       = {
    {kSubAmpAttack,     SYNTHLIB_ENV_NONE, 1.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kSubAmpDecay,      kSubAmpSustain,    0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {SYNTHLIB_ENV_NONE, kSubAmpSustain,    0.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kSubAmpRelease,    SYNTHLIB_ENV_NONE, 0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
};
static const tEnvelope     kAmpEnvelope          = {kAmpEnvStages, COUNT(kAmpEnvStages), 0.0, TIME_MAX_S, SYNTHLIB_ENV_NONE};

static const tEnvStage     kFltEnvStages[]       = {
    {kSubFltAttack,     SYNTHLIB_ENV_NONE, 1.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kSubFltDecay,      kSubFltSustain,    0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {SYNTHLIB_ENV_NONE, kSubFltSustain,    0.0, eEnvCurveLinear,  SYNTHLIB_ENV_NONE, eEnvCurveLinear},
    {kSubFltRelease,    SYNTHLIB_ENV_NONE, 0.0, eEnvCurveFalling, SYNTHLIB_ENV_NONE, eEnvCurveLinear},
};
static const tEnvelope     kFltEnvelope          = {kFltEnvStages, COUNT(kFltEnvStages), 0.0, TIME_MAX_S, SYNTHLIB_ENV_NONE};

static const tPanelControl kFltEnv[]             = {
    {kSubFltAttack,  "Attack",  ePanelDial,                 1000, NULL,    0.05},
    {kSubFltDecay,   "Decay",   ePanelDial,                 1000, NULL,     0.4},
    {kSubFltSustain, "Sustain", ePanelDial,                  100, NULL,     0.3},
    {kSubFltRelease, "Release", ePanelDial,   PERSIST_STEPS,      NULL,     0.3},
    {kSubFltAmount,  "Amount",  ePanelDial,                  100, NULL,     0.0},
    {kSubFltCurve,   "Curve",   ePanelChoice, COUNT(kCurves) - 1, kCurves,  0.0},
};

static const tPanelSection kOscSections[]        = {
    {"OSC 1",  {0.95, 0.55, 0.25}, kOsc1,   COUNT(kOsc1)  },
    {"OSC 2",  {0.95, 0.75, 0.30}, kOsc2,   COUNT(kOsc2)  },
    {"OSC 3",  {0.95, 0.75, 0.30}, kOsc3,   COUNT(kOsc3)  },
    {"UNISON", {0.95, 0.75, 0.30}, kUnison, COUNT(kUnison)},
    {"MIXER",  {0.55, 0.80, 0.85}, kMixer,  COUNT(kMixer) },
};

static const tPanelSection kFilterSections[]     = {
    {"FILTER",   {0.90, 0.55, 0.20}, kFilter,  COUNT(kFilter) },
    {"FILTER 2", {0.90, 0.55, 0.20}, kFilter2, COUNT(kFilter2)},
};

// notes §53: how deep the key must go for full level, and the curve on the way
static const char *const   kTouchCurves[]        = {"SOFT", "LINEAR", "HARD"};
static const uint8_t       kTouchCurveIds[]      = {2, 0, 3};   // yzSquared, yzLinear, yzSqRoot

static const tPanelControl kTouch[]              = {
    {kSubTouchLevel,       "Level",       ePanelDial,   100, NULL,         1.0},
    {kSubTouchSensitivity, "Sensitivity", ePanelDial,     9, NULL,         0.0},
    {kSubTouchCurve,       "Curve",       ePanelChoice,   2, kTouchCurves, 0.0},
};

static const tPanelSection kEnvSections[]        = {
    {"AMP ENV",    {0.85, 0.75, 0.25}, kAmpEnv, COUNT(kAmpEnv), &kAmpEnvelope},
    {"FILTER ENV", {0.90, 0.55, 0.20}, kFltEnv, COUNT(kFltEnv), &kFltEnvelope},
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
    {"MOD",    kModSections,    COUNT(kModSections),    NULL},
    {"FX",     kFxSections,     COUNT(kFxSections),     NULL},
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

// notes §31: exponential on the dial
static double vib_rate_hz(double normalized) {
    return VIB_RATE_MIN_HZ * pow(VIB_RATE_MAX_HZ / VIB_RATE_MIN_HZ, normalized);
}

// notes §2: macro i is the cube root, so the Osmose's knob turns like an audio taper
static double cutoff_macro(double normalized) {
    return cbrt(cutoff_hz(normalized) / CUTOFF_MAX_HZ);
}

// notes §55: an oscillator's transpose in semitones - octave, semitones and fine tune (+-50 cents)
static double fine_semitones(uint32_t fineId) {
    return panel_value(fineId) - 0.5;
}

static double osc_transpose(uint32_t id) {
    if (id == kSubOsc3Octave) {
        return (12 * (step(panel_value(kSubOsc3Octave), OCTAVE_STEPS) - 2)) + (step(panel_value(kSubOsc3Semi), SEMI_STEPS) - 12) + fine_semitones(kSubOsc3Fine);
    }

    if (id == kSubOsc1Octave) {
        return (12 * (step(panel_value(kSubOsc1Octave), OCTAVE_STEPS) - 2)) + fine_semitones(kSubOsc1Fine);
    }
    return (12 * (step(panel_value(kSubOsc2Octave), OCTAVE_STEPS) - 2)) + (step(panel_value(kSubOsc2Semi), SEMI_STEPS) - 12) + fine_semitones(kSubOsc2Fine);
}

// notes §4: X in kHz, tracking the key one to one, its zero point moved to transpose
// notes §4: X in kHz from a zero point below the keyboard (16 x the key's pitch), x 0.25, x the ratio macro
// notes §32: glide is the pitch formulas' interpolation, from the instrument's default up
static uint8_t glide_interp(double v) {
    return (uint8_t)lround(GLIDE_INTERP_MIN + (v * (100 - GLIDE_INTERP_MIN)));
}

static void pitch_formula(tHakenMessage * m, uint8_t formula, uint32_t ratioMacro) {   // ratioMacro 0: the key alone
    const tHakenPoke pokes[] = {
        {kIdFormOp,                                     0}, {kIdSgW,              0}, {kIdHeightW,          0}, {kIdScaleW,                                                                   0},
        {kIdTransX,  TRANS_KHZ                           }, {kIdMultX,  MULT_1     }, {kIdZeroX,   PITCH_ZERO},
        {kIdNegBegX,                                    0}, {kIdVBegX,            0}, {kIdNegEndX,          0}, {kIdVEndX,   HEIGHT_ONE                                                        },
        {kIdAncOp,   ANC_MUL                             }, {kIdAncVal, ANC_QUARTER}, {kIdAncOp2,  ANC_MUL   }, {kIdAncVal2, (uint8_t)((ratioMacro != 0) ? ANC_MACRO(ratioMacro) : ANC_QUARTER)},
        {kIdInterp,  glide_interp(panel_value(kSubGlide))}, // notes §32
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// the ratio macro: 2^(semitones/12) / 4, so -2..+2 octaves fit a macro's 0..1
static double ratio_macro(double semitones) {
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

// notes §5: a constant W (height x multiplier x a macro) and two ancillary operations; interpolation left alone
typedef struct {
    uint8_t multW, negW, height, macro;
    uint8_t ancOp, ancVal, ancOp2, ancVal2;
} tScaledFormula;

static void scaled_formula(tHakenMessage * m, uint8_t formula, tScaledFormula f) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,                                           0}, {kIdSgW,                                                               0}, {kIdMultW,  f.multW },
        {kIdScaleW, (uint8_t)((f.macro != 0) ? SCALE_MACRO : 0)}, {kIdSWMacr,  (uint8_t)((f.macro != 0) ? HAKEN_MACRO_SELECT(f.macro) : 0)},
        {kIdNegW,   f.negW                                     }, {kIdHeightW, f.height                                                   },
        {kIdVBegX,                                            0}, {kIdVEndX,                                                             0},
        {kIdAncOp,  f.ancOp                                    }, {kIdAncVal,  f.ancVal                                                   }, {kIdAncOp2, f.ancOp2},{kIdAncVal2, f.ancVal2},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// notes §2: 10 kHz x i^3, plus the filter envelope (formula S, already in kHz)
// notes §58: W (a macro-scaled height) + Z, Z being macro vi (ZMacr replaces the key's depth with the macro)
static void cutoff_part(tHakenMessage * m, uint8_t formula, uint8_t multW, uint8_t multZ, uint8_t ancOp, uint8_t ancVal, uint8_t ancOp2, uint8_t ancVal2) {
    bool             mod     = step(panel_value(kSubModTarget), 1) == 0;   // notes §58: Mod to the cutoff
    const tHakenPoke pokes[] = {
        {kIdFormOp,                              0}, {kIdSgW,                0}, {kIdMultW,  multW }, {kIdScaleW,  SCALE_MACRO}, {kIdSWMacr, HAKEN_MACRO_SELECT(MACRO_CUTOFF)},
        {kIdNegW,                                0}, {kIdHeightW, HEIGHT_ONE  }, {kIdVBegX,       0}, {kIdVEndX,             0},
        {kIdZMacr,  (uint8_t)(mod ? MACRO_MOD : 0)}, {kIdTransZ,  TRANS_LINEAR}, {kIdMultZ,  multZ }, {kIdNegBegZ,           0}, {kIdVBegZ,                                 0},{kIdNegEndZ, 0}, {kIdVEndZ, (uint8_t)(mod ? HEIGHT_ONE : 0)},
        {kIdHBegZ,                               0}, {kIdHEndZ,             12},
        {kIdAncOp,  ancOp                         }, {kIdAncVal,  ancVal      }, {kIdAncOp2, ancOp2}, {kIdAncVal2, ancVal2    },
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// notes §2, §58: 10 x i x (i + Mod)^2 kHz (x key tracking), plus the filter envelope (formula S, already in kHz):
// F' = (i + Mod) x i x KT, G = (10 i + 10 Mod) x F' + S
static void cutoff_formulas(tHakenMessage * m) {
    cutoff_part(m, FORM_CUTOFF_SQUARED, MULT_1, MULT_1, ANC_MUL, ANC_MACRO(MACRO_CUTOFF), OPT_MUL(FORM_KEY_TRACK));
    cutoff_part(m, FORM_CUTOFF, MULT_10, MULT_10, ANC_MUL, ANC_FORMULA(FORM_CUTOFF_SQUARED), ANC_ADD, ANC_FORMULA(FORM_FLT_ENV));
}

// notes §3: bandwidth 1 - 0.99 x ii, so turning the knob up narrows it
static void resonance_formula(tHakenMessage * m) {
    scaled_formula(m, FORM_BANDWIDTH, (tScaledFormula){MULT_1, 1, 1, MACRO_RESONANCE, ANC_ADD, ANC_ONE, ANC_MUL, ANC_ONE});
}

// notes §24: voice k's pitch x (1 + spread_k x iv), spread +-3% and +-1.2%
static const int8_t kDetuneThousandths[VOICES_MAX - 1] = {30, -30, 12, -12};

static void detune_formulas(tHakenMessage * m) {
    if (FORM_DETUNE_FIRST == 0) {   // notes §44: not in the layout - first + k would land on other formulas
        return;
    }

    for (uint32_t k = 0; k < (VOICES_MAX - 1); k++) {
        int8_t  d      = kDetuneThousandths[k];
        uint8_t negW   = (d < 0) ? 1 : 0;
        uint8_t height = (uint8_t)((d < 0) ? (100 + d) : d);   // notes §17: with NegW the height reads as h/100 - 1

        scaled_formula(m, (uint8_t)(FORM_DETUNE_FIRST + k), (tScaledFormula){MULT_0P1, negW, height, MACRO_DETUNE, ANC_ADD, ANC_ONE, OPT_MUL(FORM_VIBRATO)});
    }
}

// notes §30: Y (aftertouch) and Z squared (key depth), each up to x4 on the cutoff through its Multiply row
static void touch_formula(tHakenMessage * m, uint8_t formula, uint32_t macro, bool useZ) {
    const tHakenPoke pokes[] = {
        {kIdAncOp,  (uint8_t)((useZ || (FORM_LFO_CUTOFF != 0)) ? ANC_ADD : ANC_MUL)}, {kIdAncVal,  (uint8_t)(useZ ? ANC_FORMULA(FORM_Y_CUTOFF) : ((FORM_LFO_CUTOFF != 0) ? ANC_FORMULA(FORM_LFO_CUTOFF) : ANC_ONE))}, // notes §36, §39
        {kIdAncOp2, (uint8_t)(useZ ? ANC_ADD : ANC_MUL)                            }, {kIdAncVal2, ANC_ONE                                                                                                         }, // L': + 1; K': x 1
        {kIdFormOp, FORM_W_TIMES_SUM                                               }, {kIdSgW,                                                                                                                    0}, {kIdMultW, MULT_10}, {kIdHeightW, (uint8_t)lround(CUTOFF_MOD_MAX * 10.0)},
        {kIdScaleW, SCALE_MACRO                                                    }, {kIdSWMacr,  HAKEN_MACRO_SELECT(macro)                                                                                       },
        {kIdVBegX,                                                                0}, {kIdVEndX,                                                                                                                  0},
        {kIdTransY, TRANS_LINEAR                                                   }, {kIdMultY,   MULT_1                                                                                                          }, {kIdHBegY,       0}, {kIdHEndY,                                       12}, {kIdVBegY, 0}, {kIdVEndY, (uint8_t)(useZ ? 0 : HEIGHT_ONE)},
        {kIdTransZ, TRANS_SQUARED                                                  }, {kIdMultZ,   MULT_1                                                                                                          }, {kIdHBegZ,       0}, {kIdHEndZ,                                       12}, {kIdVBegZ, 0}, {kIdVEndZ, (uint8_t)(useZ ? HEIGHT_ONE : 0)},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// notes §31: SG5 sine, times the depth macro - alone, or times Y as well
static uint8_t lfo_shape(void) {
    return kLfoShapeIds[step(panel_value(kSubLfoShape), 1)];
}

// notes §39: with ANC_ADD and a formula, + that formula + 1 (Q'); with ANC_MUL, ANC_ONE, the LFO term alone
static void lfo_formula(tHakenMessage * m, uint8_t formula, uint8_t height, uint32_t macro, bool useY, uint8_t ancOp, uint8_t ancVal) {
    const tHakenPoke pokes[] = {
        {kIdAncOp,   ancOp                                 }, {kIdAncVal, ancVal                   }, {kIdAncOp2, ancOp                    }, {kIdAncVal2, ANC_ONE},
        {kIdFormOp,  (uint8_t)(useY ? FORM_W_TIMES_SUM : 0)}, {kIdSgW,    SG_FIRST + SG_VIBRATO - 1}, {kIdShapeW, lfo_shape()              }, {kIdMultW,   MULT_1 },
        {kIdHeightW, height                                }, {kIdScaleW, SCALE_MACRO              }, {kIdSWMacr, HAKEN_MACRO_SELECT(macro)},
        {kIdVBegX,                                        0}, {kIdVEndX,                          0},
        {kIdTransY,  TRANS_LINEAR                          }, {kIdMultY,  MULT_1                   }, {kIdHBegY,                          0}, {kIdHEndY,        12},{kIdVBegY, 0}, {kIdVEndY, (uint8_t)(useY ? HEIGHT_ONE : 0)},
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

// notes §35: the base cutoff x (key / middle C) ^ amount
static void key_formulas(tHakenMessage * m) {
    pitch_formula(m, FORM_KEY_PITCH, 0);
    scaled_formula(m, FORM_KEY_TRACK, (tScaledFormula){MULT_10, 0, KEY_TRACK_HEIGHT, 0,
                                                       ANC_MUL, ANC_FORMULA(FORM_KEY_PITCH), ANC_POW, ANC_MACRO(MACRO_KEY_TRACK)});
}

static void modulation_formulas(tHakenMessage * m) {
    touch_formula(m, FORM_Y_CUTOFF, MACRO_CUTOFF_Y, false);
    touch_formula(m, FORM_Z_CUTOFF, MACRO_CUTOFF_Z, true);
    macro_formula(m, FORM_VIB_RATE, MULT_10, MACRO_VIB_RATE);
    lfo_formula(m, FORM_VIB_Y, VIB_DEPTH_HEIGHT, MACRO_VIB_Y, true, ANC_MUL, ANC_ONE);
    lfo_formula(m, FORM_LFO_CUTOFF, LFO_CUTOFF_HEIGHT, MACRO_LFO_CUTOFF, false, ANC_MUL, ANC_ONE);
    lfo_formula(m, FORM_LFO_PW, LFO_PW_HEIGHT, MACRO_LFO_PW, false, ANC_MUL, ANC_ONE);
    key_formulas(m);
    lfo_formula(m, FORM_VIBRATO, VIB_DEPTH_HEIGHT, MACRO_VIB_DEPTH, false, ANC_ADD, ANC_FORMULA(FORM_VIB_Y));   // notes §39: + P' + 1
}

// notes §33: free time exponential on the dial; synced, the note's length at 120 BPM, which the clock divides
static double delay_time_s(double normalized) {
    return DELAY_MIN_S * pow(DELAY_MAX_S / DELAY_MIN_S, normalized);
}

static int32_t delay_sync(void) {
    return step(panel_value(kSubDelaySync), COUNT(kDelaySyncs) - 1);
}

static double delay_time_macro(void) {
    int32_t sync = delay_sync();

    return (sync > 0) ? (kDelayBeats[sync] * QUARTER_AT_120_S / DELAY_MAX_S) : (delay_time_s(panel_value(kSubDelayTime)) / DELAY_MAX_S);
}

// notes §34: every voice runs the delay's feedback and output cells, and the summed delay adds them, so each is
// divided by the polyphony (ScaleW wDivPoly), the macro coming in as an ancillary multiplier
static void shared_formula(tHakenMessage * m, uint8_t formula, uint8_t height, uint32_t macro) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,       0}, {kIdSgW,                   0}, {kIdMultW,  MULT_1 }, {kIdScaleW,  SCALE_DIV_POLY}, {kIdSWMacr, 0}, {kIdHeightW, height},
        {kIdVBegX,        0}, {kIdVEndX,                 0},
        {kIdAncOp,  ANC_MUL}, {kIdAncVal, ANC_MACRO(macro)}, {kIdAncOp2, ANC_MUL}, {kIdAncVal2, ANC_ONE       },
    };

    haken_formula(m, formula, pokes, COUNT(pokes));
}

static void delay_formulas(tHakenMessage * m) {
    bool sync = delay_sync() > 0;

    scaled_formula(m, FORM_DELAY_TIME, (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_DELAY_TIME,
                                                        sync ? ANC_DIV : ANC_MUL, sync ? ANC_CLOCK : ANC_ONE, ANC_MUL, ANC_ONE});
    shared_formula(m, FORM_DELAY_FEEDBACK, DELAY_FEEDBACK_HEIGHT, MACRO_DELAY_FEEDBACK);
    shared_formula(m, FORM_DELAY_MIX, HEIGHT_ONE, MACRO_DELAY_MIX);
}

// Sync on or off: the time formula divides by the clock or not
static void delay_sync_pokes(tHakenMessage * m) {
    bool sync = delay_sync() > 0;

    haken_formula_poke(m, FORM_DELAY_TIME, kIdAncOp, sync ? ANC_DIV : ANC_MUL);
    haken_formula_poke(m, FORM_DELAY_TIME, kIdAncVal, sync ? ANC_CLOCK : ANC_ONE);
    haken_macro(m, MACRO_DELAY_TIME, delay_time_macro());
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

// notes §62
static double env_view_value(uint32_t id, void * user) {
    (void)user;
    return panel_value(id);
}

static double env_view_seconds(uint32_t id, double normalized, void * user) {
    (void)user;

    if ((id == kSubAmpRelease) || (id == kSubFltRelease)) {
        return release_t60_s((int32_t)lround(normalized * RELEASE_PERSIST_MAX));
    }
    return env_time_s(normalized);
}

static int32_t env_view_steps(uint32_t id, void * user) {
    (void)user;
    return ((id == kSubAmpSustain) || (id == kSubFltSustain) || (id == kSubAmpRelease) || (id == kSubFltRelease)) ? 100 : 1000;
}

const tEnvValues kSubtractiveEnvValues = {env_view_value, env_view_seconds, NULL, env_view_steps, NULL};

// notes §9: a constant W - gate or SG shape - and up to two ancillary operations
typedef struct {
    uint8_t sgW, shapeW, multW;
    uint8_t ancOp, ancVal, ancOp2, ancVal2;
    uint8_t scaleMacro;                 // 0 for none
    uint8_t negW;                       // notes §17: with it, the height is read as height / 100 - 1
    uint8_t height;                     // 0 means 1.00 (HEIGHT_ONE)
    uint8_t persist;                    // persistence: the release, on the attack formulas
    uint8_t blendMacro;                 // notes §40: 0, or the macro blending persistence 0 -> 100
    uint8_t modInputs;                  // notes §58: W x (Y + Z), Y and Z the Env Amt and Mod macros
    uint8_t interp;                     // notes §61: 0 except on the amplifier
} tEnvFormula;

static uint8_t env_height(uint8_t height) {
    if (height == HEIGHT_MINUS_ONE) {
        return 0;
    }
    return (height != 0) ? height : HEIGHT_ONE;
}

static void env_formula(tHakenMessage * m, uint8_t formula, tEnvFormula f) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,                                                           0}, {kIdShapeW,    f.shapeW                                                             }, {kIdSgW,    f.sgW   }, {kIdMultW,   f.multW  },
        {kIdScaleW,   (uint8_t)((f.scaleMacro != 0) ? SCALE_MACRO : 0)         }, {kIdSWMacr,    (uint8_t)((f.scaleMacro != 0) ? HAKEN_MACRO_SELECT(f.scaleMacro) : 0)},
        {kIdNegW,     f.negW                                                   }, {kIdHeightW,   env_height(f.height)                                                 }, {kIdVBegX,         0}, {kIdVEndX,           0},
        {kIdAncOp,    f.ancOp                                                  }, {kIdAncVal,    f.ancVal                                                             }, {kIdAncOp2, f.ancOp2}, {kIdAncVal2, f.ancVal2},
        {kIdInterp,   f.interp                                                 }, // notes §14: the default 40 lagged a 10 ms attack by about as much again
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
            {kIdFormOp, FORM_W_TIMES_SUM}, {kIdYMacr, MACRO_FLT_AMOUNT}, {kIdTransY, TRANS_LINEAR}, {kIdMultY,  MULT_1      }, {kIdHBegY,      0}, {kIdHEndY, 12},
            {kIdVBegY,                 0}, {kIdVEndY, HEIGHT_ONE      }, {kIdZMacr,  MACRO_MOD   }, {kIdTransZ, TRANS_LINEAR}, {kIdMultZ, MULT_1}, {kIdHBegZ,  0},{kIdHEndZ, 12},
            {kIdVBegZ,                 0}, {kIdVEndZ, HEIGHT_ONE      },
        };

        for (uint32_t i = 0; i < COUNT(mod); i++) {   // later overrides win in haken_formula()
            all[n++] = mod[i];
        }
    }
    haken_formula(m, formula, all, n);
}

#define ANC_NONE    ANC_MUL, 3                  // multiply by 1.0: the base record's identity

// notes §20: gate x ((1 - t) + t x Z^2), Z the Osmose key's depth (0 at the top, 1 halfway down)
static uint8_t touch_floor(double touch) {
    return (uint8_t)lround((1.0 - touch) * 100.0);
}

// notes §53: Z reaches full at HEndZ twelfths of its range - 12 (the aftertouch point) down to 3
static uint8_t touch_end(void) {
    return (uint8_t)(12 - step(panel_value(kSubTouchSensitivity), 9));
}

static uint8_t touch_curve(void) {
    return kTouchCurveIds[step(panel_value(kSubTouchCurve), 2)];
}

static void amp_gate_formula(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {kIdFormOp,  FORM_W_TIMES_SUM}, {kIdSgW,     SG_GATED   }, {kIdMultW,   MULT_1}, {kIdHeightW, HEIGHT_ONE                              }, {kIdScaleW, 0},
        {kIdVBegX,                  0}, {kIdVEndX,             0},
        {kIdTransZ,  touch_curve()   }, {kIdMultZ,   MULT_1     }, {kIdNegBegZ,      0}, {kIdVBegZ,   touch_floor(panel_value(kSubTouchLevel))},
        {kIdHBegZ,                  0}, {kIdHEndZ,   touch_end()},
        {kIdNegEndZ,                0}, {kIdVEndZ,   HEIGHT_ONE },
        {kIdInterp,  GATE_INTERP     }, {kIdPersist,           0},
    };

    haken_formula(m, FORM_AMP_GATE, pokes, COUNT(pokes));
}

static uint8_t curve_shape(uint32_t id) {
    return kCurveIds[step(panel_value(id), COUNT(kCurveIds) - 1)];
}

static bool mod_to_env(void) {
    return step(panel_value(kSubModTarget), 1) == 1;
}

// notes §10, §58: the filter envelope's attack x gate x amount - the amount Env Amt, or Env Amt + Mod
static void flt_attack_formula(tHakenMessage * m) {
    const uint8_t sg3 = SG_FIRST + SG_FLT_ATTACK - 1;
    bool          env = mod_to_env();

    env_formula(m, FORM_FLT_ATTACK, (tEnvFormula){sg3, curve_shape(kSubFltCurve), MULT_10, ANC_MUL, ANC_FORMULA(FORM_FLT_GATE),
                                                  ANC_MUL, (uint8_t)(env ? ANC_ONE : ANC_MACRO(MACRO_FLT_AMOUNT)), 0, 0, 0, 0, MACRO_FLT_RELEASE,
                                                  (uint8_t)(env ? 1 : 0)});
}

static void envelope_formulas(tHakenMessage * m) {
    const uint8_t sg1 = SG_FIRST + SG_AMP_ATTACK - 1, sg2 = SG_FIRST + SG_AMP_DECAY - 1;
    const uint8_t sg3 = SG_FIRST + SG_FLT_ATTACK - 1, sg4 = SG_FIRST + SG_FLT_DECAY - 1;

    // notes §18: release is a gate with persistence; nothing is stopped at key-up
    amp_gate_formula(m);
    env_formula(m, FORM_FLT_GATE, (tEnvFormula){SG_GATED, 0, MULT_1, ANC_NONE, ANC_NONE, 0});
    // notes §29: the plain gate - stopping the attack SGs at key-up restarted the decay, a step up at release

    macro_formula(m, FORM_AMP_ATTACK_RATE, MULT_100, MACRO_AMP_ATTACK);
    macro_formula(m, FORM_AMP_DECAY_RATE, MULT_100, MACRO_AMP_DECAY);
    env_formula(m, FORM_AMP_ENDED, (tEnvFormula){sg1, SHAPE_PULSE_END, MULT_1, ANC_NONE, ANC_NONE, 0});
    env_formula(m, FORM_AMP_DECAY_START, (tEnvFormula){sg1, SHAPE_RAMP_UP, MULT_1, ANC_SUB, ANC_HALF, ANC_ADD, ANC_FORMULA(FORM_AMP_ENDED), 0, 0, HEIGHT_HALF});
    env_formula(m, FORM_AMP_ATTACK, (tEnvFormula){sg1, curve_shape(kSubAmpCurve), MULT_1, ANC_MUL, ANC_FORMULA(FORM_AMP_GATE), ANC_NONE, 0, 0, 0, 0, MACRO_AMP_RELEASE});
    // notes §16: the decay is 1 - (ramp up x depth), its SG held stopped until the attack ends
    env_formula(m, FORM_AMP, (tEnvFormula){sg2, curve_shape(kSubAmpCurve), MULT_1, ANC_ADD, ANC_ONE, ANC_MUL, ANC_FORMULA(FORM_AMP_ATTACK), MACRO_AMP_DECAY_DEPTH, 1, HEIGHT_MINUS_ONE, .interp = AMP_INTERP});

    macro_formula(m, FORM_FLT_ATTACK_RATE, MULT_100, MACRO_FLT_ATTACK);
    macro_formula(m, FORM_FLT_DECAY_RATE, MULT_100, MACRO_FLT_DECAY);
    env_formula(m, FORM_FLT_ENDED, (tEnvFormula){sg3, SHAPE_PULSE_END, MULT_1, ANC_NONE, ANC_NONE, 0});
    env_formula(m, FORM_FLT_DECAY_START, (tEnvFormula){sg3, SHAPE_RAMP_UP, MULT_1, ANC_SUB, ANC_HALF, ANC_ADD, ANC_FORMULA(FORM_FLT_ENDED), 0, 0, HEIGHT_HALF});
    // notes §10: the amount (macro iii) multiplies the attack, so the sustain macro stands alone
    flt_attack_formula(m);
    env_formula(m, FORM_FLT_ENV, (tEnvFormula){sg4, curve_shape(kSubFltCurve), MULT_1, ANC_ADD, ANC_ONE, ANC_MUL, ANC_FORMULA(FORM_FLT_ATTACK),
                                               MACRO_FLT_DECAY_DEPTH, 1, HEIGHT_MINUS_ONE});
}

// notes §12: every cell of the layout, used both to write it and to recognise it
typedef struct {
    uint8_t row, column, formula;
} tCell;

// notes §24: a WaveBank's columns are A (amplitude), F1..F5 (one wave each), D (duty), oD
#define WAVE_A_COLUMN(first)           (first)
#define WAVE_F_COLUMN(first, voice)    ((first) + (voice))
#define WAVE_D_COLUMN(first)           ((first) + 6)

typedef struct {
    uint8_t row, column;
    int8_t  role;                       // -1: the constant
    uint8_t constant;
    uint8_t blocks;                     // 0: always
    uint8_t notBlocks;                  // notes §47: 0, or absent while all of these are on
} tCellDef;

static const tCellDef kCellDefs[] = {
    {kHakenRowDirect1,                    WAVE_F_COLUMN(kHakenColBankA1,                       1), R_OSC1_PITCH,                          0,                              0},
    {kHakenRowDirect1,                    WAVE_F_COLUMN(kHakenColBankB1,                       1), R_OSC2_PITCH,                          0, kBlockOsc2                    },
    {kHakenRowDirect1,                    WAVE_D_COLUMN(kHakenColBankA1),       R_OSC1_SHAPE,                 0,                         0},
    {kHakenRowDirect1,                    WAVE_D_COLUMN(kHakenColBankB1),       R_OSC2_SHAPE,                 0, kBlockOsc2},
    {kHakenRowDirect1,                    WAVE_A_COLUMN(kHakenColBankA1),       R_OSC1_LEVEL,                 0,                         0},
    {kHakenRowDirect1,                    WAVE_A_COLUMN(kHakenColBankB1),       R_OSC2_LEVEL,                 0, kBlockOsc2},
    {kHakenRowDirect1,                    HAKEN_OSCFIL_F_COLUMN(BANK_FILTER),   R_CUTOFF,                     0,                         0},
    {kHakenRowDirect1,                    HAKEN_OSCFIL_B_COLUMN(BANK_FILTER),   R_BANDWIDTH,                  0,                         0},
    {kHakenRowOscFil1 + BANK_FILTER - 1,  kHakenColSL,                          R_AMP,                        0,                          0, kBlockFilter2 | kBlockF2Series},
    {kHakenRowOscFil1 + BANK_FILTER - 1,  kHakenColSR,                          R_AMP,                        0,                          0, kBlockFilter2 | kBlockF2Series},
    {kHakenRowDirect1,                    HAKEN_SG_F_COLUMN(SG_AMP_ATTACK),     R_AMP_ATTACK_RATE,            0,                         0},
    {kHakenRowDirect1,                    HAKEN_SG_T_COLUMN(SG_AMP_ATTACK),                    -1, kHakenMatW,                           0},
    {kHakenRowDirect1,                    HAKEN_SG_F_COLUMN(SG_AMP_DECAY),      R_AMP_DECAY_RATE,             0,                         0},
    {kHakenRowDirect1,                    HAKEN_SG_T_COLUMN(SG_AMP_DECAY),      R_AMP_DECAY_START,            0,                         0},
    {kHakenRowDirect1,                    HAKEN_SG_F_COLUMN(SG_FLT_ATTACK),     R_FLT_ATTACK_RATE,            0,                         0},
    {kHakenRowDirect1,                    HAKEN_SG_T_COLUMN(SG_FLT_ATTACK),                    -1, kHakenMatW,                           0},
    {kHakenRowDirect1,                    HAKEN_SG_F_COLUMN(SG_FLT_DECAY),      R_FLT_DECAY_RATE,             0,                         0},
    {kHakenRowDirect1,                    HAKEN_SG_T_COLUMN(SG_FLT_DECAY),      R_FLT_DECAY_START,            0,                         0},
    {kHakenRowMultiply,                   HAKEN_OSCFIL_F_COLUMN(BANK_FILTER),   R_Z_CUTOFF,                   0, kBlockCutoffMod},           // notes §30
    {kHakenRowDirect1,                    HAKEN_SG_F_COLUMN(SG_VIBRATO),        R_VIB_RATE,                   0, kBlockLfo},                 // notes §31
    {kHakenRowDirect1,                    HAKEN_SG_T_COLUMN(SG_VIBRATO),                       -1, kHakenMatW,   kBlockLfo},
    {kHakenRowMultiply,                   WAVE_F_COLUMN(kHakenColBankA1,                       1), R_VIBRATO,                             0, kBlockLfo                     },
    {kHakenRowMultiply,                   WAVE_F_COLUMN(kHakenColBankB1,                       1), R_VIBRATO,                             0, kBlockLfo | kBlockOsc2        },
    {kHakenRowDirect1,                    kHakenColBankC1 + 1,                  R_DELAY_TIME,                 0, kBlockDelay},               // notes §33
    {kHakenRowBankC,                      kHakenColSL,                          R_DELAY_MIX,                  0, kBlockDelay},
    {kHakenRowBankC,                      kHakenColSR,                          R_DELAY_MIX,                  0, kBlockDelay},
    {kHakenRowDirect1,                    HAKEN_OSCFIL_F_COLUMN(BANK_OSC3),     R_OSC3_PITCH,                 0, kBlockOsc3},                // notes §45
    {kHakenRowDirect1,                    HAKEN_OSCFIL_B_COLUMN(BANK_OSC3),     R_OSC3_SHAPE,                 0, kBlockOsc3},
    {kHakenRowMultiply,                   HAKEN_OSCFIL_F_COLUMN(BANK_OSC3),     R_VIBRATO,                    0, kBlockLfo | kBlockOsc3},
    {kHakenRowDirect1,                    HAKEN_OSCFIL_F_COLUMN(BANK_FILTER2),  R_CUTOFF2,                    0, kBlockFilter2},             // notes §47
    {kHakenRowDirect1,                    HAKEN_OSCFIL_B_COLUMN(BANK_FILTER2),  R_BANDWIDTH,                  0, kBlockFilter2},
    {kHakenRowMultiply,                   HAKEN_OSCFIL_F_COLUMN(BANK_FILTER2),  R_Z_CUTOFF,                   0, kBlockCutoffMod | kBlockFilter2},
    {kHakenRowOscFil1 + BANK_FILTER2 - 1, kHakenColSL,                          R_AMP,                        0, kBlockFilter2},
    {kHakenRowOscFil1 + BANK_FILTER2 - 1, kHakenColSR,                          R_AMP,                        0, kBlockFilter2},
    // notes §27: last and back to back - the instrument misses what comes a little after them
    {kHakenRowOscFil1 + BANK_FILTER - 1,  HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER2),                -1, kHakenMatOne, kBlockFilter2 | kBlockF2Series},
    {kHakenRowBankA,                      HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER2),                -1, kHakenMatOne, kBlockFilter2,              kBlockF2Series                },
    {kHakenRowBankB,                      HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER2),                -1, kHakenMatOne, kBlockFilter2 | kBlockOsc2, kBlockF2Series                },
    {kHakenRowNoise,                      HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER2), R_NOISE_LEVEL,                0, kBlockFilter2,              kBlockF2Series                },
    {kHakenRowOscFil1 + BANK_OSC3 - 1,    HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER2), R_OSC3_LEVEL,                 0, kBlockFilter2 | kBlockOsc3, kBlockF2Series                },
    {kHakenRowOscFil1 + BANK_FILTER2 - 1, kHakenColBankC1,                      R_AMP,                        0, kBlockDelay | kBlockFilter2 | kBlockF2Series},
    {kHakenRowOscFil1 + BANK_OSC3 - 1,    HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER),  R_OSC3_LEVEL,                 0, kBlockOsc3},
    {kHakenRowBankA,                      HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER),                 -1, kHakenMatOne,                         0},
    {kHakenRowBankB,                      HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER),                 -1, kHakenMatOne, kBlockOsc2},
    {kHakenRowNoise,                      HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER),  R_NOISE_LEVEL,                0,                         0},
    {kHakenRowOscFil1 + BANK_FILTER - 1,  kHakenColBankC1,                      R_AMP,                        0, kBlockDelay,                kBlockFilter2 | kBlockF2Series},// notes §33: after the amplifier
    {kHakenRowBankC,                      kHakenColBankC1,                      R_DELAY_FEEDBACK,             0, kBlockDelay},
};

static tCell          gCells[COUNT(kCellDefs)]; // the layout's cells, made by lay_out()
static uint32_t       gCellCount;

static bool role_needed(int role, uint32_t mask) {
    uint8_t blocks = kRoleBlocks[role];

    return (mask & blocks) == blocks;
}

// notes §44: number the formulas of the blocks in mask, and list the cells; returns the formulas used
static uint32_t lay_out(uint32_t mask) {
    uint8_t next = 1;

    for (int r = 0; r < kRoleCount; r++) {
        gForm[r] = role_needed(r, mask) ? (uint8_t)(r + 1) : 0;   // notes §44: each role has its own slot, so a block switch moves nothing
        next     = role_needed(r, mask) ? (uint8_t)(next + 1) : next;
    }

    gMask      = mask;
    gLaidOut   = true;
    gCellCount = 0;

    for (uint32_t i = 0; i < COUNT(kCellDefs); i++) {
        const tCellDef * d = &kCellDefs[i];

        if (  ((mask & d->blocks) == d->blocks) && ((d->notBlocks == 0) || ((mask & d->notBlocks) != d->notBlocks))
           && ((d->role < 0) || (gForm[d->role] != 0))) {
            gCells[gCellCount++] = (tCell){
                d->row, d->column, (uint8_t)((d->role < 0) ? d->constant : gForm[d->role])
            };
        }
    }

    return (uint32_t)(next - 1);
}

static uint32_t formulas_for(uint32_t mask) {
    uint32_t used = 0;

    for (int r = 0; r < kRoleCount; r++) {
        used += role_needed(r, mask) ? 1u : 0u;
    }

    return used;
}

// notes §44: the blocks the panel's On buttons ask for
static const struct {
    uint32_t id;
    uint32_t block;
} kBlockButtons[] = {
    {kSubOsc2On, kBlockOsc2}, {kSubOsc3On, kBlockOsc3}, {kSubFilter2On, kBlockFilter2}, {kSubFilter2Routing, kBlockF2Series}, {kSubUnisonOn, kBlockUnison}, {kSubLfoOn, kBlockLfo}, {kSubCutoffModOn, kBlockCutoffMod}, {kSubDelayOn, kBlockDelay},
};

static uint32_t panel_mask(void) {
    uint32_t mask = 0;

    // (series means nothing without filter 2: cleared below)

    for (uint32_t k = 0; k < COUNT(kBlockButtons); k++) {
        mask |= (step(panel_value(kBlockButtons[k].id), 1) != 0) ? kBlockButtons[k].block : 0u;
    }

    if ((mask & kBlockFilter2) == 0) {
        mask &= ~(uint32_t)kBlockF2Series;
    }
    return mask;
}

// the blocks a control belongs to: shown "off" while any of them is
static uint32_t control_blocks(uint32_t id) {
    switch (id) {
        case kSubOsc2Fine:
        case kSubOsc2Type:
        case kSubOsc2Shape:
        case kSubOsc2Octave:
        case kSubOsc2Semi:
        case kSubMixOsc2:
            return kBlockOsc2;

        case kSubOsc2Voices:
            return kBlockOsc2;

        case kSubFilter2Routing:
        case kSubFilter2Type:
        case kSubFilter2Slope:
        case kSubFilter2Cutoff:
            return kBlockFilter2;

        case kSubOsc3Fine:
        case kSubOsc3Type:
        case kSubOsc3Shape:
        case kSubOsc3Octave:
        case kSubOsc3Semi:
        case kSubMixOsc3:
            return kBlockOsc3;

        case kSubDetune:
            return kBlockUnison;

        case kSubVibRate:
        case kSubLfoShape:
        case kSubVibDepth:
        case kSubVibAftertouch:
        case kSubLfoPw:
            return kBlockLfo;

        case kSubLfoCutoff:
            return kBlockLfo | kBlockCutoffMod;

        case kSubCutoffAftertouch:
        case kSubCutoffKeyDepth:
        case kSubKeyTrack:
            return kBlockCutoffMod;

        case kSubDelaySync:
        case kSubDelayTime:
        case kSubDelayFeedback:
        case kSubDelayMix:
            return kBlockDelay;

        default:
            return 0;
    }
}

static bool control_blocks_button(uint32_t id) {
    for (uint32_t k = 0; k < COUNT(kBlockButtons); k++) {
        if (kBlockButtons[k].id == id) {
            return true;
        }
    }

    return false;
}

// a test aid (OSMOSER_BLOCKS): set the On buttons from a mask
void subtractive_set_blocks(uint32_t mask) {
    for (uint32_t k = 0; k < COUNT(kBlockButtons); k++) {
        panel_set_value(kBlockButtons[k].id, ((mask & kBlockButtons[k].block) != 0) ? 1.0 : 0.0);
    }
}

static bool gLayoutChanged = false;

void subtractive_request_layout_change(void) {
    gLayoutChanged = true;
}

bool subtractive_take_layout_change(void) {
    bool changed = gLayoutChanged;

    gLayoutChanged = false;
    return changed;
}

static void ensure_laid_out(void) {
    if (!gLaidOut) {
        lay_out(kBlockAll);
    }
}

static void sg_types(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_AMP_ATTACK), HAKEN_SG_SINGLE_CYCLE}, {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_AMP_DECAY), HAKEN_SG_SINGLE_CYCLE},
        {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_FLT_ATTACK), HAKEN_SG_SINGLE_CYCLE}, {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_FLT_DECAY), HAKEN_SG_SINGLE_CYCLE},
        {(uint8_t)HAKEN_MAT_POKE_SG_TYPE(SG_VIBRATO),    HAKEN_SG_CONTINUOUS  },
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

// notes §24: banks A and B are WaveBanks
static void wave_banks(tHakenMessage * m) {
    const tHakenPoke pokes[] = {
        {kHakenMatPokeBankA, kHakenBankWaveBank    }, {kHakenMatPokeBankB,   kHakenBankWaveBank},
        {kHakenMatPokeBankC, kHakenBankCSummedDelay}, {kHakenMatPokeTimeSel, DELAY_TIME_SEL    }, // notes §33
    };

    haken_pokes(m, kHakenStreamMat, pokes, ((gMask & kBlockDelay) != 0) ? COUNT(pokes) : 2);   // notes §44: bank C only with the delay
}

static void wave_type(tHakenMessage * m, uint8_t pokeId, double v) {
    const tHakenPoke poke = {pokeId, (uint8_t)step(v, COUNT(kOscTypes) - 1)};

    haken_pokes(m, kHakenStreamMat, &poke, 1);
}

// voices 2..n: the pitch on Direct1 and a detune multiplier on the Multiply row; the rest cleared if asked
static void voice_cells(tHakenMessage * m, uint8_t firstColumn, uint8_t pitchFormula, double v, bool clearRest) {
    int32_t voices = 1 + step(v, VOICES_MAX - 1);

    if (((gMask & kBlockUnison) == 0) || ((firstColumn == kHakenColBankB1) && ((gMask & kBlockOsc2) == 0))) {   // notes §44
        return;
    }

    for (int32_t voice = 2; voice <= VOICES_MAX; voice++) {
        bool    on     = voice <= voices;
        uint8_t column = (uint8_t)WAVE_F_COLUMN(firstColumn, voice);

        if (!on && !clearRest) {
            break;
        }
        haken_matrix_cell(m, kHakenRowDirect1, column, on ? pitchFormula : 0);
        haken_matrix_cell(m, kHakenRowMultiply, column, on ? (uint8_t)(FORM_DETUNE_FIRST + voice - 2) : 0);
    }
}

// notes §10: macro iii carries the amount, m19 one minus the sustain
static void filter_env_depths(tHakenMessage * m) {
    haken_macro(m, MACRO_FLT_DECAY_DEPTH, 1.0 - panel_value(kSubFltSustain));
    haken_macro(m, MACRO_FLT_AMOUNT, panel_value(kSubFltAmount));
}

// notes §54: Type and Slope to OscFilTyp and OscFilOpt - LP and HP at 6 and 18 dB are the 1-pole filters
// (cascaded x1, x3), the rest 2-pole cascades; BP, notch and shelves have only 2-pole steps, 6 and 18 rounding up
static void filter_pokes_for(uint32_t typeId, uint32_t slopeId, uint8_t * typ, uint8_t * opt) {
    static const uint8_t kOnePole[SLOPE_STEPS + 1] = {1, 0, 1, 0, 0, 0};
    static const uint8_t kOptLP[SLOPE_STEPS + 1]   = {0, 0, 2, 1, 2, 3};
    static const uint8_t kOpt2[SLOPE_STEPS + 1]    = {0, 0, 1, 1, 2, 3};
    int32_t              type                      = step(panel_value(typeId), COUNT(kFilterTypes) - 1);
    int32_t              slope                     = step(panel_value(slopeId), SLOPE_STEPS);

    if (type >= FILTER_LADDER) {
        *typ = kHakenFilLadder;
        *opt = (uint8_t)(type - FILTER_LADDER);
    } else if ((type <= 1) && kOnePole[slope]) {
        *typ = (type == 0) ? (uint8_t)kHakenFilLowPass1 : (uint8_t)kHakenFilHighPass1;
        *opt = kOptLP[slope];
    } else {
        *typ = kFilterIds[type];
        *opt = (type <= 1) ? kOptLP[slope] : kOpt2[slope];
    }
}

// the reverse, for a read-back; false if the type is not one the panel offers
static bool filter_choices_for(uint8_t typ, uint8_t opt, int * type, int * slope) {
    static const int kFrom1[4] = {0, 1, 2, 3};   // 1-pole x1..x4: 6, 12, 18, 24 dB
    static const int kFrom2[4] = {1, 3, 4, 5};   // 2-pole x1..x4: 12, 24, 36, 48 dB

    *slope = -1;

    if (typ == kHakenFilLadder) {
        *type = FILTER_LADDER + ((opt != 0) ? 1 : 0);
        return opt <= 1;
    }

    if ((typ == kHakenFilLowPass1) || (typ == kHakenFilHighPass1)) {
        *type  = (typ == kHakenFilLowPass1) ? 0 : 1;
        *slope = kFrom1[opt & 3];
        return opt <= 3;
    }
    *type  = index_of(kFilterIds, COUNT(kFilterIds), typ);

    if (*type >= 0) {
        *slope = kFrom2[opt & 3];
    }
    return (*type >= 0) && (opt <= 3);
}

static void filter_type(tHakenMessage * m) {
    uint8_t    typ, opt;

    filter_pokes_for(kSubFilterType, kSubFilterSlope, &typ, &opt);

    tHakenPoke pokes[] = {
        {(uint8_t)HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER), typ}, {(uint8_t)HAKEN_MAT_POKE_OSCFIL_OPT(BANK_FILTER), opt},
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

// notes §47: filter 2's type and slope, as filter 1's
static void filter2_type(tHakenMessage * m) {
    uint8_t    typ, opt;

    filter_pokes_for(kSubFilter2Type, kSubFilter2Slope, &typ, &opt);

    tHakenPoke pokes[] = {
        {(uint8_t)HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER2), typ}, {(uint8_t)HAKEN_MAT_POKE_OSCFIL_OPT(BANK_FILTER2), opt},
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

static double f2_cutoff_macro(double v) {
    return pow(2.0, (6.0 * v) - 3.0) / 8.0;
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
    kHeldTouchEnd,
    kHeldTouchCurve,
    kHeldInterp,
    kHeldKinds
};

static const uint8_t kHeldIds[kHeldKinds] = {63, 58, 61, 62, 48};   // idPersist, idVBegZ, idHEndZ, idTransZ, idInterp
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

static void play_mode(tHakenMessage * m) {
    bool             mono    = step(panel_value(kSubPlayMode), 1) == 1;
    const tHakenPoke pokes[] = {
        {MAT_POKE_POLY,       mono ? (uint8_t)1 : kPolyphonyIds[step(panel_value(kSubPolyphony), COUNT(kPolyphonyIds) - 1)]},
        {MAT_POKE_EXPANDABLE,                                                                0}, // notes §21, §51: expansion lost notes - voices on other DSPs played nothing
        {MAT_POKE_MONO_FUNC,  (uint8_t)(kMonoFuncIds[step(panel_value(kSubMonoMode),             COUNT(kMonoModes) - 1)] + (MONO_LOUDEST * step(panel_value(kSubMonoPriority), 1)))},
    };

    haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
}

// one control's messages, appended
static void control_messages(tHakenMessage * m, uint32_t id, double v) {
    switch (id) {
        case kSubOsc1Type:
            wave_type(m, kHakenMatPokeBankParamA, v);
            break;
        case kSubOsc2Type:
            wave_type(m, kHakenMatPokeBankParamB, v);
            break;
        case kSubOsc1Shape:
            haken_macro(m, MACRO_OSC1_SHAPE, v * PW_MAX);
            break;
        case kSubOsc2Shape:
            haken_macro(m, MACRO_OSC2_SHAPE, v * PW_MAX);
            break;
        case kSubOsc1Voices:
            voice_cells(m, kHakenColBankA1, FORM_OSC1_PITCH, v, true);
            break;
        case kSubOsc2Voices:
            voice_cells(m, kHakenColBankB1, FORM_OSC2_PITCH, v, true);
            break;
        case kSubDetune:
            haken_macro(m, MACRO_DETUNE, v);
            break;
        case kSubMixNoise:
            haken_macro(m, MACRO_NOISE_LEVEL, v);
            break;
        case kSubVibRate:
            haken_macro(m, MACRO_VIB_RATE, vib_rate_hz(v) / VIB_RATE_MAX_HZ);
            break;
        case kSubVibDepth:
            haken_macro(m, MACRO_VIB_DEPTH, v);
            break;
        case kSubVibAftertouch:
            haken_macro(m, MACRO_VIB_Y, v);
            break;
        case kSubCutoffAftertouch:
            haken_macro(m, MACRO_CUTOFF_Y, v);
            break;
        case kSubCutoffKeyDepth:
            haken_macro(m, MACRO_CUTOFF_Z, v);
            break;
        case kSubDelaySync:
            delay_sync_pokes(m);
            break;
        case kSubLfoShape:
        {
            const uint8_t readers[] = {FORM_VIBRATO, FORM_VIB_Y, FORM_LFO_CUTOFF, FORM_LFO_PW};

            for (uint32_t k = 0; k < COUNT(readers); k++) {
                haken_formula_poke(m, readers[k], kIdShapeW, lfo_shape());
            }

            break;
        }
        case kSubPolyphony:
        case kSubMonoPriority:
            play_mode(m);
            break;
        case kSubAmpCurve:
            haken_formula_poke(m, FORM_AMP_ATTACK, kIdShapeW, curve_shape(kSubAmpCurve));
            haken_formula_poke(m, FORM_AMP, kIdShapeW, curve_shape(kSubAmpCurve));
            break;
        case kSubFltCurve:
            haken_formula_poke(m, FORM_FLT_ATTACK, kIdShapeW, curve_shape(kSubFltCurve));
            haken_formula_poke(m, FORM_FLT_ENV, kIdShapeW, curve_shape(kSubFltCurve));
            break;
        case kSubLfoCutoff:
            haken_macro(m, MACRO_LFO_CUTOFF, v);
            break;
        case kSubLfoPw:
            haken_macro(m, MACRO_LFO_PW, v);
            break;
        case kSubKeyTrack:
            haken_macro(m, MACRO_KEY_TRACK, v);
            break;
        case kSubModCutoff:
            haken_macro(m, MACRO_MOD, v);
            break;
        case kSubModTarget:
            cutoff_formulas(m);
            flt_attack_formula(m);
            break;
        case kSubReverbOn:
        case kSubReverbType:
        {
            const tHakenPoke pokes[] = {
                {MAT_POKE_RECI_TYPE, kReverbTypeIds[step(panel_value(kSubReverbType),               1)]},
                {MAT_POKE_NO_RECIRC, (uint8_t)((step(panel_value(kSubReverbOn),       1) != 0) ? 0 : 1)},
            };

            haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
            break;
        }
        case kSubReverbDiffuse:
        case kSubReverbDamping:
        case kSubReverbDarkness:
        case kSubReverbDecay:
        case kSubReverbPreDelay:
        case kSubReverbHpf:

            for (uint32_t k = 0; k < COUNT(kReverbDialId); k++) {
                if (kReverbDialId[k] == id) {
                    haken_cc(m, kHakenCh1, kReverbDialCc[k], (uint8_t)step(v, 127));
                }
            }

            break;
        case kSubDelayTime:
            haken_macro(m, MACRO_DELAY_TIME, delay_time_macro());
            break;
        case kSubDelayFeedback:
            haken_macro(m, MACRO_DELAY_FEEDBACK, v);
            break;
        case kSubDelayMix:
            haken_macro(m, MACRO_DELAY_MIX, v);
            break;
        case kSubGlide:
            hold_poke(FORM_OSC1_PITCH, kHeldInterp, glide_interp(v));
            hold_poke(FORM_OSC2_PITCH, kHeldInterp, glide_interp(v));
            break;
        case kSubOsc1Octave:
        case kSubOsc1Fine:
            haken_macro(m, MACRO_OSC1_RATIO, ratio_macro(osc_transpose(kSubOsc1Octave)));
            break;
        case kSubOsc2Octave:
        case kSubOsc2Semi:
        case kSubOsc2Fine:
            haken_macro(m, MACRO_OSC2_RATIO, ratio_macro(osc_transpose(kSubOsc2Octave)));
            break;
        case kSubOsc3Octave:
        case kSubOsc3Semi:
        case kSubOsc3Fine:
            haken_macro(m, MACRO_OSC3_RATIO, ratio_macro(osc_transpose(kSubOsc3Octave)));
            break;
        case kSubOsc3Shape:
            haken_macro(m, MACRO_OSC3_SHAPE, v);
            break;
        case kSubFilter2Type:
        case kSubFilter2Slope:
            filter2_type(m);
            break;
        case kSubFilter2Cutoff:
            haken_macro(m, MACRO_F2_CUTOFF, f2_cutoff_macro(v));
            break;
        case kSubMixOsc3:
            haken_macro(m, MACRO_OSC3_LEVEL, v);
            break;
        case kSubOsc3Type:
        {
            const tHakenPoke pokes[] = {
                {(uint8_t)HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC3), kOsc3TypeIds[step(v, COUNT(kOsc3TypeIds) - 1)]},
                {(uint8_t)HAKEN_MAT_POKE_OSCFIL_OPT(BANK_OSC3),                   0}, // PWM linear
            };

            haken_pokes(m, kHakenStreamMat, pokes, COUNT(pokes));
            break;
        }
        case kSubMixOsc1:
            haken_macro(m, MACRO_OSC1_LEVEL, v);
            break;
        case kSubMixOsc2:
            haken_macro(m, MACRO_OSC2_LEVEL, v);
            break;
        case kSubFilterType:
        case kSubFilterSlope:
            filter_type(m);
            break;
        case kSubFilterCutoff:
            haken_macro(m, MACRO_CUTOFF, cutoff_macro(v));
            break;
        case kSubFilterResonance:
            haken_macro(m, MACRO_RESONANCE, v);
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
        case kSubTouchSensitivity:
            hold_poke(FORM_AMP_GATE, kHeldTouchEnd, touch_end());
            break;
        case kSubTouchCurve:
            hold_poke(FORM_AMP_GATE, kHeldTouchCurve, touch_curve());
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
            haken_macro(m, MACRO_AMP_RELEASE, v);   // notes §40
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
            haken_macro(m, MACRO_FLT_RELEASE, v);
            break;
        default:
            break;
    }
}

void subtractive_changed(uint32_t id, double normalized) {
    tHakenMessage m;

    ensure_laid_out();

    // notes §62: a Stack of 2 or more needs the unison block - switch it on, which lays the stack out too
    if (((id == kSubOsc1Voices) || (id == kSubOsc2Voices)) && (step(normalized, VOICES_MAX - 1) > 0) && ((gMask & kBlockUnison) == 0)) {
        panel_set_value(kSubUnisonOn, 1.0);
        id = kSubUnisonOn;
    }

    for (uint32_t k = 0; k < COUNT(kBlockButtons); k++) {
        if (kBlockButtons[k].id == id) {   // notes §44: a block on or off is a new layout
            uint32_t needed = formulas_for(panel_mask());

            if (needed > (HAKEN_FORMULAS - 1)) {
                char text[160];

                panel_set_value(id, 0.0);
                snprintf(text, sizeof(text), "That needs %u formulas and the EaganMatrix has %d. Switch another block off first.",
                         (unsigned)needed, HAKEN_FORMULAS - 1);
                show_alert("Not enough formulas", text);
                return;
            }
            gLayoutChanged = true;
            return;
        }
    }

    haken_message_clear(&m);
    control_messages(&m, id, normalized);
    haken_midi_send(&m);
}

// notes §25: the knobs' names (ConText: name_tag per macro, g1/g2 for v/vi), category and author, as factory presets write them
#define SUBTRACTIVE_MACRO_NAMES \
   "i=Cutoff_cutoff ii=Resonance_filterReso iii=EnvAmt_envAmt iv=Release_release g1=Osc1_level g2=Mod_modulation\nC=CL_AN_SY_WB\nA=Osmoser"

static bool routing_cell(uint32_t i) {
    return (gCells[i].column == HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER)) || (gCells[i].column == HAKEN_OSCFIL_IN_COLUMN(BANK_FILTER2))
           || (gCells[i].column == kHakenColBankC1);
}

// notes §44: every formula of the layout, in batches under HAKEN_MESSAGE_MAX
static void send_formulas(void) {
    static tHakenMessage m;

    haken_message_clear(&m);
    pitch_formula(&m, FORM_OSC1_PITCH, MACRO_OSC1_RATIO);
    pitch_formula(&m, FORM_OSC2_PITCH, MACRO_OSC2_RATIO);
    scaled_formula(&m, FORM_OSC1_SHAPE, (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_OSC1_SHAPE, OPT_ADD(FORM_LFO_PW), ANC_MUL, ANC_ONE});   // notes §36
    scaled_formula(&m, FORM_OSC2_SHAPE, (tScaledFormula){MULT_1, 0, HEIGHT_ONE, MACRO_OSC2_SHAPE, OPT_ADD(FORM_LFO_PW), ANC_MUL, ANC_ONE});
    macro_formula(&m, FORM_OSC1_LEVEL, MULT_1, MACRO_OSC1_LEVEL);
    macro_formula(&m, FORM_OSC2_LEVEL, MULT_1, MACRO_OSC2_LEVEL);
    macro_formula(&m, FORM_NOISE_LEVEL, MULT_1, MACRO_NOISE_LEVEL);
    cutoff_formulas(&m);
    resonance_formula(&m);
    detune_formulas(&m);
    haken_midi_send(&m);
    haken_message_clear(&m);
    modulation_formulas(&m);
    delay_formulas(&m);
    pitch_formula(&m, FORM_OSC3_PITCH, MACRO_OSC3_RATIO);   // notes §45
    macro_formula(&m, FORM_OSC3_SHAPE, MULT_1, MACRO_OSC3_SHAPE);
    macro_formula(&m, FORM_OSC3_LEVEL, MULT_1, MACRO_OSC3_LEVEL);
    haken_midi_send(&m);
    haken_message_clear(&m);
    // notes §47: filter 2 follows filter 1's whole cutoff, x 2^offset; resonance as filter 1's
    scaled_formula(&m, FORM_CUTOFF2, (tScaledFormula){MULT_10, 0, 80, MACRO_F2_CUTOFF, ANC_MUL, ANC_FORMULA(FORM_CUTOFF), ANC_MUL, ANC_ONE});
    haken_midi_send(&m);               // notes §6: in batches, each under HAKEN_MESSAGE_MAX, a pause between
    haken_message_clear(&m);
    envelope_formulas(&m);
    haken_midi_send(&m);
    haken_message_clear(&m);
}

// notes §44: never past the formulas there are - switch blocks off from the last added until it fits
static void fit_blocks(void) {
    for (int32_t k = (int32_t)COUNT(kBlockButtons) - 1; (k >= 0) && (formulas_for(panel_mask()) > (HAKEN_FORMULAS - 1)); k--) {
        if (step(panel_value(kBlockButtons[k].id), 1) != 0) {
            fprintf(stderr, "Osmoser: not enough formulas; block %u switched off\n", (unsigned)kBlockButtons[k].block);
            panel_set_value(kBlockButtons[k].id, 0.0);
        }
    }
}

// notes §60: the master settings the panel does not show, put to neutral so nothing of the previous sound remains
static void neutral_master(tHakenMessage * m) {
    static const uint8_t kOff[] = {19, 25, 85, 93};   // AudIn, RoundRate, EqMix, CoThMix (the compressor's mix)

    for (uint32_t k = 0; k < COUNT(kOff); k++) {
        haken_cc(m, kHakenCh1, kOff[k], 0);
    }
}

// notes §6
void subtractive_send_template(void) {
    static tHakenMessage m;

    fit_blocks();
    lay_out(panel_mask());   // notes §44

    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatClear);
    haken_midi_send(&m);               // notes §27
    haken_message_clear(&m);
    haken_midi_pause(BANK_PAUSE_MS);

    send_formulas();
    structural_pokes(&m);
    haken_midi_send(&m);               // notes §27
    haken_message_clear(&m);
    haken_midi_pause(BANK_PAUSE_MS);

    // notes §27: every value first and the cells routing sources into the filter last - the instrument goes deaf
    // a while after those, so nothing may follow them; a read-back mends whatever they took with them (§28)
    for (uint32_t i = 0; i < gCellCount; i++) {
        if (!routing_cell(i)) {
            paced_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula, TEMPLATE_CELL_PAUSE_MS);
        }
    }

    voice_cells(&m, kHakenColBankA1, FORM_OSC1_PITCH, panel_value(kSubOsc1Voices), false);   // notes §24: the matrix is empty already
    voice_cells(&m, kHakenColBankB1, FORM_OSC2_PITCH, panel_value(kSubOsc2Voices), false);
    haken_midi_send(&m);
    haken_message_clear(&m);

    for (uint32_t id = 0; id < kSubControlCount; id++) {
        if (  (id == kSubTouchLevel) || (id == kSubMonoMode)
           || (id == kSubFilterSlope) || (id == kSubOsc1Voices) || (id == kSubOsc2Voices) || (id == kSubGlide)
           || (id == kSubDelaySync) || (id == kSubLfoShape) || (id == kSubPolyphony) || (id == kSubMonoPriority) || (id == kSubAmpCurve) || (id == kSubFltCurve) || control_blocks_button(id) || structural(id) || (id == kSubTouchSensitivity) || (id == kSubTouchCurve) || (id == kSubModTarget)) { // in a formula, or sent with another
        } else if (id != kSubOsc2Semi) {                                                                                                                                                                                                                                                              // Octave 2 sends Semi's ratio too
            control_messages(&m, id, panel_value(id));
        }
    }

    haken_macro(&m, MACRO_LAYOUT, (double)(gMask + 1) / 0x2000);   // notes §44
    neutral_master(&m);                                            // notes §60
    haken_text_stream(&m, kHakenStreamText, SUBTRACTIVE_MACRO_NAMES);
    haken_text_stream(&m, kHakenStreamName, SUBTRACTIVE_PRESET_NAME);

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (routing_cell(i)) {
            haken_matrix_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula);
        }
    }

    haken_midi_send(&m);
}

// notes §28: what a read-back shows missing, one cell at a time, a pause after each routing cell
// notes §27: the settings that make the instrument rebuild a voice - and go deaf a while - sent together
static bool structural(uint32_t id) {
    return (id == kSubOsc1Type) || (id == kSubOsc2Type) || (id == kSubOsc3Type) || (id == kSubFilterType) || (id == kSubFilterSlope)
           || (id == kSubReverbType) || (id == kSubReverbOn) || (id == kSubFilter2Type) || (id == kSubFilter2Slope) || (id == kSubPlayMode) || (id == kSubMonoMode) || (id == kSubPolyphony) || (id == kSubMonoPriority);
}

static void structural_pokes(tHakenMessage * m) {
    sg_types(m);
    wave_banks(m);
    control_messages(m, kSubOsc1Type, panel_value(kSubOsc1Type));
    control_messages(m, kSubOsc2Type, panel_value(kSubOsc2Type));
    control_messages(m, kSubOsc3Type, panel_value(kSubOsc3Type));
    control_messages(m, kSubReverbType, panel_value(kSubReverbType));
    filter_type(m);

    if (gMask & kBlockFilter2) {
        filter2_type(m);
    }
    play_mode(m);

    const tHakenPoke pedal = {MAT_POKE_PEDAL2, CC_MACRO_VI};   // notes §56: the mod slider to Mod (vi)

    haken_pokes(m, kHakenStreamMat, &pedal, 1);
}

static bool filter2_ok(const tHakenPreset * p) {
    uint8_t typ, opt;

    filter_pokes_for(kSubFilter2Type, kSubFilter2Slope, &typ, &opt);

    return (p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER2)] == typ) && (p->matPoke[HAKEN_MAT_POKE_OSCFIL_OPT(BANK_FILTER2)] == opt);
}

// notes §49: the structural settings that differ from the read-back, each alone; true if any was sent
static bool structural_differences(tHakenMessage * m, const tHakenPreset * p) {
    uint32_t start   = m->length;
    uint8_t  typ, opt;

    filter_pokes_for(kSubFilterType, kSubFilterSlope, &typ, &opt);

    bool     delayOk = ((gMask & kBlockDelay) == 0)
                       || ((p->matPoke[kHakenMatPokeBankC] == kHakenBankCSummedDelay) && (p->matPoke[kHakenMatPokeTimeSel] == DELAY_TIME_SEL));

    if ((p->matPoke[kHakenMatPokeBankA] != kHakenBankWaveBank) || (p->matPoke[kHakenMatPokeBankB] != kHakenBankWaveBank) || !delayOk) {
        wave_banks(m);
    }

    if (p->matPoke[kHakenMatPokeBankParamA] != step(panel_value(kSubOsc1Type), COUNT(kOscTypes) - 1)) {
        control_messages(m, kSubOsc1Type, panel_value(kSubOsc1Type));
    }

    if ((gMask & kBlockOsc2) && (p->matPoke[kHakenMatPokeBankParamB] != step(panel_value(kSubOsc2Type), COUNT(kOscTypes) - 1))) {
        control_messages(m, kSubOsc2Type, panel_value(kSubOsc2Type));
    }

    if ((gMask & kBlockOsc3) && (p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC3)] != kOsc3TypeIds[step(panel_value(kSubOsc3Type), COUNT(kOsc3TypeIds) - 1)])) {
        control_messages(m, kSubOsc3Type, panel_value(kSubOsc3Type));
    }

    if ((p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER)] != typ) || (p->matPoke[HAKEN_MAT_POKE_OSCFIL_OPT(BANK_FILTER)] != opt)) {
        filter_type(m);
    }

    if ((gMask & kBlockFilter2) && !filter2_ok(p)) {
        filter2_type(m);
    }
    bool    mono = step(panel_value(kSubPlayMode), 1) == 1;
    uint8_t poly = mono ? (uint8_t)1 : kPolyphonyIds[step(panel_value(kSubPolyphony), COUNT(kPolyphonyIds) - 1)];

    if ((p->matPoke[MAT_POKE_POLY] != poly) || (p->matPoke[MAT_POKE_EXPANDABLE] != 0)) {   // notes §51
        play_mode(m);
    }

    if (  (p->matPoke[MAT_POKE_NO_RECIRC] != ((step(panel_value(kSubReverbOn), 1) != 0) ? 0 : 1))
       || (p->matPoke[MAT_POKE_RECI_TYPE] != kReverbTypeIds[step(panel_value(kSubReverbType), 1)])) {
        control_messages(m, kSubReverbOn, panel_value(kSubReverbOn));
    }

    if (p->matPoke[MAT_POKE_PEDAL2] != CC_MACRO_VI) {
        const tHakenPoke poke = {MAT_POKE_PEDAL2, CC_MACRO_VI};

        haken_pokes(m, kHakenStreamMat, &poke, 1);
    }
    return m->length != start;
}

// notes §27: every matrix write costs the instrument a moment; a cell alone, then a pause
static void paced_cell(tHakenMessage * m, uint8_t row, uint8_t column, uint8_t value, double pauseMs) {
    haken_matrix_cell(m, row, column, value);
    haken_midi_send(m);
    haken_message_clear(m);
    haken_midi_pause(pauseMs);
}

// notes §48: every control's value that is not structural, and the layout description
static void value_messages(tHakenMessage * m) {
    for (uint32_t id = 0; id < kSubControlCount; id++) {
        if (  (id == kSubTouchLevel) || (id == kSubMonoMode)
           || (id == kSubFilterSlope) || (id == kSubOsc1Voices) || (id == kSubOsc2Voices) || (id == kSubGlide)
           || (id == kSubOsc2Semi) || (id == kSubFilterType) || (id == kSubDelaySync) || (id == kSubLfoShape) || (id == kSubPolyphony) || (id == kSubMonoPriority) || (id == kSubAmpCurve) || (id == kSubFltCurve) || control_blocks_button(id) || structural(id) || (id == kSubTouchSensitivity) || (id == kSubTouchCurve) || (id == kSubModTarget)) {
        } else {
            control_messages(m, id, panel_value(id));
        }
    }

    haken_macro(m, MACRO_LAYOUT, (double)(gMask + 1) / 0x2000);
}

// notes §48: after a template has landed the panel is the truth - its values again, never the instrument's back
void subtractive_send_values(void) {
    static tHakenMessage m;

    haken_message_clear(&m);
    value_messages(&m);
    haken_midi_send(&m);
}

// notes §28: a cell the layout has - one of its fixed cells, or a further voice's pitch or detune
static bool expected_cell(uint32_t row, uint32_t column) {
    for (uint32_t i = 0; i < gCellCount; i++) {
        if ((gCells[i].row == row) && (gCells[i].column == column)) {
            return true;
        }
    }

    if ((gMask & kBlockUnison) && ((row == kHakenRowDirect1) || (row == kHakenRowMultiply))) {
        for (int32_t voice = 2; voice <= VOICES_MAX; voice++) {
            bool a = (int32_t)(1 + step(panel_value(kSubOsc1Voices), VOICES_MAX - 1)) >= voice;
            bool b = ((gMask & kBlockOsc2) != 0) && ((int32_t)(1 + step(panel_value(kSubOsc2Voices), VOICES_MAX - 1)) >= voice);

            if ((a && (column == WAVE_F_COLUMN(kHakenColBankA1, voice))) || (b && (column == WAVE_F_COLUMN(kHakenColBankB1, voice)))) {
                return true;
            }
        }
    }
    return false;
}

void subtractive_send_missing(const tHakenPreset * p) {
    static tHakenMessage m;

    haken_message_clear(&m);

    // a cell that is not the layout's - often a Row lost in a deaf spell, its Col and MatVal landing on the row before
    for (uint32_t r = 0; r < HAKEN_ROWS; r++) {
        for (uint32_t c = 0; c < HAKEN_COLUMNS; c++) {
            if ((p->matrix[r][c] != 0) && !expected_cell(r, c)) {
                paced_cell(&m, (uint8_t)r, (uint8_t)c, 0, MEND_CELL_PAUSE_MS);
            }
        }
    }

    haken_midi_send(&m);
    haken_message_clear(&m);

    if (structural_differences(&m, p)) {   // notes §28: only the settings that differ - each deafens the instrument a while
        haken_midi_send(&m);
        haken_message_clear(&m);
        haken_midi_pause(BANK_PAUSE_MS);
    }

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (!routing_cell(i) && (p->matrix[gCells[i].row][gCells[i].column] != gCells[i].formula)) {
            paced_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula, MEND_CELL_PAUSE_MS);
        }
    }

    voice_cells(&m, kHakenColBankA1, FORM_OSC1_PITCH, panel_value(kSubOsc1Voices), true);
    voice_cells(&m, kHakenColBankB1, FORM_OSC2_PITCH, panel_value(kSubOsc2Voices), true);
    haken_midi_send(&m);
    haken_message_clear(&m);

    value_messages(&m);                // the values, in case the deaf spell took them
    haken_midi_send(&m);
    haken_message_clear(&m);

    for (uint32_t i = 0; i < gCellCount; i++) {          // last, each on its own
        if (routing_cell(i) && (p->matrix[gCells[i].row][gCells[i].column] != gCells[i].formula)) {
            haken_matrix_cell(&m, gCells[i].row, gCells[i].column, gCells[i].formula);
            haken_midi_send(&m);
            haken_message_clear(&m);
            haken_midi_pause(REWIRE_PAUSE_MS);
        }
    }
}

bool subtractive_text(uint32_t id, double v, char * out, size_t size) {
    uint32_t blocks = control_blocks(id);

    if ((id >= kSubReverbType) && (id <= kSubReverbHpf) && (step(panel_value(kSubReverbOn), 1) == 0)) {   // notes §52
        snprintf(out, size, "off");
        return true;
    }

    if ((id == kSubReverbMix) && (step(panel_value(kSubReverbOn), 1) == 0)) {
        snprintf(out, size, "off");
        return true;
    }

    if ((blocks != 0) && ((panel_mask() & blocks) != blocks)) {   // notes §44
        snprintf(out, size, "off");
        return true;
    }

    switch (id) {
        case kSubDelayTime:

            if (delay_sync() > 0) {
                snprintf(out, size, "%s", "SYNC");
            } else if (delay_time_s(v) < 1.0) {
                snprintf(out, size, "%d ms", (int)lround(delay_time_s(v) * 1000.0));
            } else {
                snprintf(out, size, "%.2f s", delay_time_s(v));
            }
            return true;

        case kSubReverbDiffuse:
        case kSubReverbDamping:
        case kSubReverbDarkness:
        case kSubReverbDecay:
        case kSubReverbPreDelay:
        case kSubReverbHpf:
        case kSubReverbMix:
            snprintf(out, size, "%d", step(v, 127));   // notes §38: the instrument's own 0..127
            return true;

        case kSubDelayFeedback:
            snprintf(out, size, "%d%%", (int)lround(v * DELAY_FEEDBACK_HEIGHT));
            return true;

        case kSubOsc1Shape:
        case kSubOsc2Shape:
        case kSubOsc3Shape:
        case kSubMixOsc3:
        case kSubModCutoff:
            snprintf(out, size, "%d%%", (int)lround(v * 100.0));   // notes §58: its octaves depend on the cutoff
            return true;

        case kSubLfoCutoff:
        case kSubLfoPw:
        case kSubKeyTrack:
        case kSubDelayMix:
        case kSubMixNoise:
        case kSubGlide:
            snprintf(out, size, "%d%%", (int)lround(v * 100.0));
            return true;

        case kSubVibRate:
            snprintf(out, size, "%.2f Hz", vib_rate_hz(v));
            return true;

        case kSubVibDepth:          // Aftertouch: at full Y
        case kSubVibAftertouch:
            snprintf(out, size, "%d c", (int)lround(1200.0 * log2(1.0 + (VIB_DEPTH_HEIGHT / 100.0 * v))));
            return true;

        case kSubCutoffAftertouch:  // at full Y or Z
        case kSubCutoffKeyDepth:
            snprintf(out, size, "+%.1f oct", log2(1.0 + (CUTOFF_MOD_MAX * v)));
            return true;

        case kSubDetune:     // the outer voices' offset
            snprintf(out, size, "%d c", (int)lround(1200.0 * log2(1.0 + (kDetuneThousandths[0] / 1000.0 * v))));
            return true;

        case kSubTouchSensitivity:
            snprintf(out, size, "full at %d%%", (int)lround(100.0 * touch_end() / 12.0));
            return true;

        case kSubFilter2Cutoff:
            snprintf(out, size, "%+.1f oct", (6.0 * v) - 3.0);
            return true;

        case kSubFilterSlope:
        case kSubFilter2Slope:
        {
            uint8_t typ, opt;

            (void)v;
            filter_pokes_for((id == kSubFilter2Slope) ? kSubFilter2Type : kSubFilterType, id, &typ, &opt);

            if (typ == kHakenFilLadder) {
                snprintf(out, size, "24 fixed");   // notes §54: the ladders do not cascade
            } else {
                bool onePole = (typ == kHakenFilLowPass1) || (typ == kHakenFilHighPass1);

                snprintf(out, size, "%d dB", (onePole ? 6 : 12) * (1 + opt));
            }
            return true;
        }

        case kSubOsc1Fine:
        case kSubOsc2Fine:
        case kSubOsc3Fine:
            snprintf(out, size, "%+d c", (int)lround((v - 0.5) * 100.0));
            return true;

        case kSubOsc2Semi:
        case kSubOsc3Semi:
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
            double t = release_t60_s((int32_t)lround(v * RELEASE_PERSIST_MAX));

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

// notes §24: how many voices a bank has - 1 plus each further F column carrying its pitch and detune, in order
static int32_t voices_in(const tHakenPreset * p, uint8_t firstColumn, uint8_t pitchFormula) {
    int32_t voices = 1;

    if (((gMask & kBlockUnison) == 0) || ((firstColumn == kHakenColBankB1) && ((gMask & kBlockOsc2) == 0))) {
        return 1;
    }

    while (  (voices < VOICES_MAX)
          && (p->matrix[kHakenRowDirect1][WAVE_F_COLUMN(firstColumn, voices + 1)] == pitchFormula)
          && (p->matrix[kHakenRowMultiply][WAVE_F_COLUMN(firstColumn, voices + 1)] == (FORM_DETUNE_FIRST + voices - 1))) {
        voices++;
    }
    return voices;
}

static bool filter_known_bank(const tHakenPreset * p, uint32_t bank) {
    uint8_t type = p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(bank)];
    uint8_t opt  = p->matPoke[HAKEN_MAT_POKE_OSCFIL_OPT(bank)];

    int     t, sl;

    return filter_choices_for(type, opt, &t, &sl);
}

static bool filter_known(const tHakenPreset * p) {
    uint8_t type = p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER)];
    uint8_t opt  = p->matPoke[HAKEN_MAT_POKE_OSCFIL_OPT(BANK_FILTER)];

    int     t, sl;

    return filter_choices_for(type, opt, &t, &sl);
}

static const char * gMismatch = "";

const char * subtractive_mismatch(void) {
    return gMismatch;
}

static bool layout_matches(const tHakenPreset * p) {
    uint32_t used     = 0;
    uint32_t expected = gCellCount + (2u * (uint32_t)((voices_in(p, kHakenColBankA1, FORM_OSC1_PITCH) - 1) + (voices_in(p, kHakenColBankB1, FORM_OSC2_PITCH) - 1)));

    for (uint32_t r = 0; r < HAKEN_ROWS; r++) {
        for (uint32_t c = 0; c < HAKEN_COLUMNS; c++) {
            used += (p->matrix[r][c] != 0) ? 1u : 0u;
        }
    }

    if (used != expected) {
        static char text[96];

        snprintf(text, sizeof(text), "%u matrix cells where layout %u has %u", (unsigned)used, (unsigned)gMask, (unsigned)expected);
        gMismatch = text;
        return false;
    }

    for (uint32_t i = 0; i < gCellCount; i++) {
        if (p->matrix[gCells[i].row][gCells[i].column] != gCells[i].formula) {
            static char text[96];

            snprintf(text, sizeof(text), "row %u column %u holds %u, not %u", gCells[i].row, gCells[i].column,
                     p->matrix[gCells[i].row][gCells[i].column], gCells[i].formula);
            gMismatch = text;
            return false;
        }
    }

    if ((p->matPoke[kHakenMatPokeBankA] != kHakenBankWaveBank) || (p->matPoke[kHakenMatPokeBankParamA] >= COUNT(kOscTypes))) {
        gMismatch = "bank A (oscillator 1)";
        return false;
    }

    if (((gMask & kBlockOsc2) != 0) && ((p->matPoke[kHakenMatPokeBankB] != kHakenBankWaveBank) || (p->matPoke[kHakenMatPokeBankParamB] >= COUNT(kOscTypes)))) {
        gMismatch = "bank B (oscillator 2)";
        return false;
    }

    if (((gMask & kBlockOsc3) != 0) && (index_of(kOsc3TypeIds, COUNT(kOsc3TypeIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC3)]) < 0)) {
        gMismatch = "oscillator 3's type";
        return false;
    }

    if (((gMask & kBlockDelay) != 0) && (p->matPoke[kHakenMatPokeBankC] != kHakenBankCSummedDelay)) {
        gMismatch = "bank C (the delay)";
        return false;
    }

    if ((gMask & kBlockFilter2) && !filter_known_bank(p, BANK_FILTER2)) {
        gMismatch = "filter 2's type";
        return false;
    }

    if (!filter_known(p)) {
        gMismatch = "the filter type";
        return false;
    }
    return true;
}

// notes §49: while our own template or block switch is landing, the layout to find is the panel's, not the one
// the instrument's m48 still describes
bool subtractive_matches_intended(const tHakenPreset * p) {
    lay_out(panel_mask());
    return layout_matches(p);
}

// notes §44: the block mask written in m48 says which layout to expect; every cell of it must be there
bool subtractive_matches(const tHakenPreset * p) {
    long     word     = lround(p->macro[MACRO_LAYOUT] * 0x2000);
    uint8_t  keepForm[kRoleCount];
    uint32_t keepMask = gMask;
    bool     keepLaid = gLaidOut;

    if ((word < 1) || (word > kBlockAll + 1)) {   // the mask + 1, so an untouched macro (0) is no layout
        gMismatch = "no layout description (m48)";
        return false;
    }
    memcpy(keepForm, gForm, sizeof(gForm));
    lay_out((uint32_t)(word - 1));

    if (layout_matches(p)) {
        return true;
    }
    lay_out(keepMask);                         // not ours: the layout the panel edits stays as it was
    memcpy(gForm, keepForm, sizeof(gForm));
    gLaidOut = keepLaid;
    return false;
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
    double hz = macro * macro * macro * CUTOFF_MAX_HZ;

    return (hz <= CUTOFF_MIN_HZ) ? 0.0 : clamp01(log(hz / CUTOFF_MIN_HZ) / log(CUTOFF_MAX_HZ / CUTOFF_MIN_HZ));
}

static void set_choice(uint32_t id, int index, int32_t steps) {
    if (index >= 0) {
        panel_set_value(id, (double)index / steps);
    }
}

static double semitones_from_ratio(double macro) {
    return (macro > 0.0) ? (12.0 * log2(macro * 4.0)) : 0.0;
}

// notes §55: octave, semitones and the fine tune left over
static void read_back_one(double total, uint32_t octaveId, uint32_t semiId, uint32_t fineId) {
    int32_t octave = (int32_t)lround(total / 12.0);
    double  rest;
    int32_t semi   = 0;

    octave = (octave < -2) ? -2 : ((octave > 2) ? 2 : octave);
    rest   = total - (12.0 * octave);

    if (semiId != 0) {
        semi = (int32_t)lround(rest);
        semi = (semi < -12) ? -12 : ((semi > 12) ? 12 : semi);
        panel_set_value(semiId, (double)(semi + 12) / SEMI_STEPS);
    }
    panel_set_value(octaveId, (double)(octave + 2) / OCTAVE_STEPS);
    panel_set_value(fineId, clamp01(0.5 + (rest - semi)));
}

static void read_back_transpose(const tHakenPreset * p) {
    read_back_one(semitones_from_ratio(p->macro[MACRO_OSC1_RATIO]), kSubOsc1Octave, 0, kSubOsc1Fine);
    read_back_one(semitones_from_ratio(p->macro[MACRO_OSC2_RATIO]), kSubOsc2Octave, kSubOsc2Semi, kSubOsc2Fine);
    read_back_one(semitones_from_ratio(p->macro[MACRO_OSC3_RATIO]), kSubOsc3Octave, kSubOsc3Semi, kSubOsc3Fine);
}

static int nearest_polyphony(uint8_t poly) {
    int best = 0;

    for (uint32_t k = 0; k < COUNT(kPolyphonyIds); k++) {
        if (abs(kPolyphonyIds[k] - poly) < abs(kPolyphonyIds[best] - poly)) {
            best = (int)k;
        }
    }

    return best;
}

// notes §13
void subtractive_read_back(const tHakenPreset * p) {
    for (uint32_t k = 0; k < COUNT(kBlockButtons); k++) {   // notes §44: as subtractive_matches() found the layout
        panel_set_value(kBlockButtons[k].id, ((gMask & kBlockButtons[k].block) != 0) ? 1.0 : 0.0);
    }

    set_choice(kSubOsc1Type, p->matPoke[kHakenMatPokeBankParamA], COUNT(kOscTypes) - 1);
    set_choice(kSubOsc2Type, p->matPoke[kHakenMatPokeBankParamB], COUNT(kOscTypes) - 1);
    set_choice(kSubOsc1Voices, voices_in(p, kHakenColBankA1, FORM_OSC1_PITCH) - 1, VOICES_MAX - 1);
    set_choice(kSubOsc2Voices, voices_in(p, kHakenColBankB1, FORM_OSC2_PITCH) - 1, VOICES_MAX - 1);

    uint8_t filterType = p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER)];
    uint8_t filterOpt  = p->matPoke[HAKEN_MAT_POKE_OSCFIL_OPT(BANK_FILTER)];

    int     choiceType, choiceSlope;

    if (filter_choices_for(filterType, filterOpt, &choiceType, &choiceSlope)) {
        set_choice(kSubFilterType, choiceType, COUNT(kFilterTypes) - 1);
        set_choice(kSubFilterSlope, choiceSlope, SLOPE_STEPS);
    }
    panel_set_value(kSubOsc1Shape, clamp01(p->macro[MACRO_OSC1_SHAPE] / PW_MAX));
    panel_set_value(kSubOsc2Shape, clamp01(p->macro[MACRO_OSC2_SHAPE] / PW_MAX));
    panel_set_value(kSubMixOsc1, clamp01(p->macro[MACRO_OSC1_LEVEL]));
    panel_set_value(kSubMixOsc2, clamp01(p->macro[MACRO_OSC2_LEVEL]));
    panel_set_value(kSubMixNoise, clamp01(p->macro[MACRO_NOISE_LEVEL]));
    panel_set_value(kSubDetune, clamp01(p->macro[MACRO_DETUNE]));
    panel_set_value(kSubOsc3Shape, clamp01(p->macro[MACRO_OSC3_SHAPE]));

    if (p->macro[MACRO_F2_CUTOFF] > 0.0) {
        panel_set_value(kSubFilter2Cutoff, clamp01((log2(p->macro[MACRO_F2_CUTOFF] * 8.0) + 3.0) / 6.0));
    }
    uint8_t f2Type     = p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_FILTER2)];
    uint8_t f2Opt      = p->matPoke[HAKEN_MAT_POKE_OSCFIL_OPT(BANK_FILTER2)];

    if (filter_choices_for(f2Type, f2Opt, &choiceType, &choiceSlope)) {
        set_choice(kSubFilter2Type, choiceType, COUNT(kFilterTypes) - 1);
        set_choice(kSubFilter2Slope, choiceSlope, SLOPE_STEPS);
    }
    panel_set_value(kSubMixOsc3, clamp01(p->macro[MACRO_OSC3_LEVEL]));
    set_choice(kSubOsc3Type, index_of(kOsc3TypeIds, COUNT(kOsc3TypeIds), p->matPoke[HAKEN_MAT_POKE_OSCFIL_TYPE(BANK_OSC3)]), COUNT(kOsc3TypeIds) - 1);
    panel_set_value(kSubAmpRelease, clamp01(p->macro[MACRO_AMP_RELEASE]));
    panel_set_value(kSubFltRelease, clamp01(p->macro[MACRO_FLT_RELEASE]));
    panel_set_value(kSubVibRate, (p->macro[MACRO_VIB_RATE] > 0.0)
                    ? clamp01(log(p->macro[MACRO_VIB_RATE] * VIB_RATE_MAX_HZ / VIB_RATE_MIN_HZ) / log(VIB_RATE_MAX_HZ / VIB_RATE_MIN_HZ)) : 0.0);
    panel_set_value(kSubVibDepth, clamp01(p->macro[MACRO_VIB_DEPTH]));
    panel_set_value(kSubVibAftertouch, clamp01(p->macro[MACRO_VIB_Y]));
    panel_set_value(kSubCutoffAftertouch, clamp01(p->macro[MACRO_CUTOFF_Y]));
    panel_set_value(kSubCutoffKeyDepth, clamp01(p->macro[MACRO_CUTOFF_Z]));
    panel_set_value(kSubDelayFeedback, clamp01(p->macro[MACRO_DELAY_FEEDBACK]));
    panel_set_value(kSubDelayMix, clamp01(p->macro[MACRO_DELAY_MIX]));
    panel_set_value(kSubLfoCutoff, clamp01(p->macro[MACRO_LFO_CUTOFF]));
    panel_set_value(kSubLfoPw, clamp01(p->macro[MACRO_LFO_PW]));
    panel_set_value(kSubKeyTrack, clamp01(p->macro[MACRO_KEY_TRACK]));
    panel_set_value(kSubModCutoff, clamp01(p->macro[MACRO_MOD]));
    set_choice(kSubReverbType, index_of(kReverbTypeIds, COUNT(kReverbTypeIds), p->matPoke[MAT_POKE_RECI_TYPE]), 1);
    panel_set_value(kSubReverbOn, (p->matPoke[MAT_POKE_NO_RECIRC] == 0) ? 1.0 : 0.0);

    for (uint32_t k = 0; k < COUNT(kReverbDialId); k++) {
        panel_set_value(kReverbDialId[k], p->ch1[kReverbDialCc[k]] / 127.0);
    }

    panel_set_value(kSubFilterCutoff, cutoff_from_macro(p->macro[MACRO_CUTOFF]));
    panel_set_value(kSubFilterResonance, clamp01(p->macro[MACRO_RESONANCE]));

    panel_set_value(kSubAmpAttack, time_from_rate_macro(p->macro[MACRO_AMP_ATTACK]));
    panel_set_value(kSubAmpDecay, time_from_rate_macro(p->macro[MACRO_AMP_DECAY]));
    panel_set_value(kSubAmpSustain, clamp01(1.0 - p->macro[MACRO_AMP_DECAY_DEPTH]));
    panel_set_value(kSubFltAttack, time_from_rate_macro(p->macro[MACRO_FLT_ATTACK]));
    panel_set_value(kSubFltDecay, time_from_rate_macro(p->macro[MACRO_FLT_DECAY]));

    panel_set_value(kSubFltAmount, clamp01(p->macro[MACRO_FLT_AMOUNT]));
    panel_set_value(kSubFltSustain, clamp01(1.0 - p->macro[MACRO_FLT_DECAY_DEPTH]));
    read_back_transpose(p);

    if (p->matPoke[MAT_POKE_POLY] > 1) {
        set_choice(kSubPolyphony, nearest_polyphony(p->matPoke[MAT_POKE_POLY]), COUNT(kPolyphonyIds) - 1);
    }
    panel_set_value(kSubPlayMode, (p->matPoke[MAT_POKE_POLY] == 1) ? 1.0 : 0.0);
    uint8_t monoFunc = p->matPoke[MAT_POKE_MONO_FUNC];

    if ((monoFunc >= 3) && (monoFunc <= 8)) {   // notes §43
        set_choice(kSubMonoMode, (monoFunc - 3) % 3, COUNT(kMonoModes) - 1);
        set_choice(kSubMonoPriority, (monoFunc - 3) / 3, 1);
    }
    panel_set_value(kSubPreGain, p->ch1[CC_PRE] / 127.0);
    panel_set_value(kSubPostGain, p->ch1[CC_POST] / 127.0);
    panel_set_value(kSubReverbMix, p->ch1[CC_RECI_MIX] / 127.0);
}

// The formulas a read-back needs that the configuration reply does not carry
// notes §46: every formula in the layout, to check after a template
uint32_t subtractive_layout_formulas(uint8_t * out) {
    uint32_t count = 0;

    ensure_laid_out();

    for (int r = 0; r < kRoleCount; r++) {
        if (gForm[r] != 0) {
            out[count++] = gForm[r];
        }
    }

    return count;
}

uint32_t subtractive_formula_list(uint8_t * out) {
    ensure_laid_out();

    const uint8_t wanted[] = {FORM_CUTOFF, FORM_AMP_GATE, FORM_AMP_ATTACK, FORM_FLT_ATTACK, FORM_OSC1_PITCH, FORM_DELAY_TIME, FORM_VIBRATO};
    uint32_t      count    = 0;

    for (uint32_t i = 0; i < COUNT(wanted); i++) {
        if (wanted[i] != 0) {
            out[count++] = wanted[i];
        }
    }

    return count;
}

bool subtractive_formulas_complete(const tHakenPreset * p) {
    uint8_t  formulas[HAKEN_FORMULAS];
    uint32_t count = subtractive_formula_list(formulas);

    for (uint32_t i = 0; i < count; i++) {
        if (!p->formulaRead[formulas[i]]) {
            return false;
        }
    }

    return true;
}

void subtractive_read_back_formulas(const tHakenPreset * p) {
    if (p->formulaRead[FORM_AMP_GATE]) {
        panel_set_value(kSubTouchLevel, clamp01(1.0 - (p->formula[FORM_AMP_GATE][kIdVBegZ] / 100.0)));
        panel_set_value(kSubTouchSensitivity, clamp01((12.0 - p->formula[FORM_AMP_GATE][kIdHEndZ]) / 9.0));
        set_choice(kSubTouchCurve, index_of(kTouchCurveIds, COUNT(kTouchCurveIds), p->formula[FORM_AMP_GATE][kIdTransZ]), 2);
    }

    if (p->formulaRead[FORM_OSC1_PITCH]) {
        int32_t interp = p->formula[FORM_OSC1_PITCH][kIdInterp];

        panel_set_value(kSubGlide, clamp01((double)(interp - GLIDE_INTERP_MIN) / (100 - GLIDE_INTERP_MIN)));
    }

    if (p->formulaRead[FORM_CUTOFF]) {   // notes §58: Mod on the cutoff's Z, or on the envelope's
        panel_set_value(kSubModTarget, (p->formula[FORM_CUTOFF][kIdZMacr] == MACRO_MOD) ? 0.0 : 1.0);
    }

    if (p->formulaRead[FORM_AMP_ATTACK]) {
        set_choice(kSubAmpCurve, index_of(kCurveIds, COUNT(kCurveIds), p->formula[FORM_AMP_ATTACK][kIdShapeW]), COUNT(kCurveIds) - 1);
    }

    if (p->formulaRead[FORM_FLT_ATTACK]) {
        set_choice(kSubFltCurve, index_of(kCurveIds, COUNT(kCurveIds), p->formula[FORM_FLT_ATTACK][kIdShapeW]), COUNT(kCurveIds) - 1);
    }

    if (p->formulaRead[FORM_VIBRATO]) {
        set_choice(kSubLfoShape, index_of(kLfoShapeIds, COUNT(kLfoShapeIds), p->formula[FORM_VIBRATO][kIdShapeW]), 1);
    }

    if (p->formulaRead[FORM_DELAY_TIME]) {   // notes §33: synced when the time divides by the clock
        double macro  = p->macro[MACRO_DELAY_TIME];
        int    synced = 0;

        if (p->formula[FORM_DELAY_TIME][kIdAncOp] == ANC_DIV) {
            for (uint32_t k = 1; k < COUNT(kDelayBeats); k++) {
                if (fabs(macro - (kDelayBeats[k] * QUARTER_AT_120_S / DELAY_MAX_S)) < 0.005) {
                    synced = (int)k;
                }
            }
        }
        panel_set_value(kSubDelaySync, (double)synced / (COUNT(kDelaySyncs) - 1));

        if ((synced == 0) && (macro > 0.0)) {
            panel_set_value(kSubDelayTime, clamp01(log(macro * DELAY_MAX_S / DELAY_MIN_S) / log(DELAY_MAX_S / DELAY_MIN_S)));
        }
    }
}

// notes §49: a block switched while the edit buffer holds our layout - every formula rewritten in place (each role
// keeps its slot), then only the cells and settings that differ, against the last read-back; no matrix clear
void subtractive_change_layout(const tHakenPreset * p) {
    fit_blocks();
    lay_out(panel_mask());
    haken_formula_skip_unchanged(true);   // the instrument holds our verified layout: only what changes
    send_formulas();
    haken_formula_skip_unchanged(false);
    subtractive_send_missing(p);
}
