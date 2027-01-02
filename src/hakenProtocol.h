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
// Notes: Docs/code-notes/hakenProtocol.c.md - "// notes §k" refers there.

#ifndef __HAKEN_PROTOCOL_H__
#define __HAKEN_PROTOCOL_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Names follow Haken Audio's HakenMidi.h, so the two can be read side by side.
enum {
    kHakenCh1               = 0,
    kHakenCh16              = 15,

    kHakenCcFormSel         = 34,
    kHakenCcMatDecLo        = 42,
    kHakenCcMatDecHi        = 43,
    kHakenCcRow             = 40,
    kHakenCcCol             = 41,
    kHakenCcMatVal          = 44,
    kHakenCcMatOp           = 45,
    kHakenCcBankH           = 0,
    kHakenCcBankL           = 32,
    kHakenCcGrid            = 51,
    kHakenCcStream          = 56,
    kHakenCcFracPed         = 86,   // low 7 bits of macros m7..m48, sent just before their cc
    kHakenCcFracPedEx       = 97,   // low 7 bits of macros m49..m90
    kHakenCcVersHi          = 102,
    kHakenCcVersLo          = 103,
    kHakenCcCvcHi           = 104,
    kHakenCcTask            = 109,
    kHakenCcStore           = 112,  // writes the edit buffer into the slot BankH and BankL chose: never without being asked
    kHakenCcUsage           = 114,  // UsgDisp: processing usage, sent with the heartbeat
    kHakenCcEditor          = 116,

    kHakenStreamName        = 0,
    kHakenStreamText        = 1,
    kHakenStreamGraph       = 2,    // GraphO1 3, GraphO2 4
    kHakenStreamGraphT0     = 5,    // GraphT1 6
    kHakenStreamFloat       = 10,
    kHakenStreamKinetic     = 11,
    kHakenStreamBiqSin      = 12,
    kHakenStreamConv        = 14,
    kHakenStreamThumb       = 15,
    kHakenStreamForm        = 19,   // s_Form_Poke
    kHakenStreamMat         = 20,   // s_Mat_Poke
    kHakenStreamGraphPoke   = 21,   // GraphO1 22, GraphO2 23
    kHakenStreamKineticPoke = 24,
    kHakenStreamBiqSinPoke  = 25,
    kHakenStreamConvPoke    = 26,
    kHakenStreamEnd         = 127,

    kHakenTaskConfig        = 16,   // configToMidi
    kHakenTaskUserNames     = 32,   // the user presets' names, then the current configuration
    kHakenTaskSysNames      = 39,
    kHakenTaskSysEnd        = 40,
    kHakenTaskSysBegin      = 49,
    kHakenTaskUserBegin     = 54,
    kHakenTaskUserEnd       = 55,
    kHakenTaskReducePoly    = 10,   // tx: the instrument shows "Reduce Polyphony"

    kHakenMatColFloat       = 106,  // ccMatOp: send the column's value as s_Float, over and over
    kHakenMatNoFloat        = 107,
    kHakenMatFormFloat      = 108,
    kHakenMatSendArrays     = 114,
    kHakenMatSelPos         = 127,
    kHakenMatClear          = 125,  // ccMatOp: clear the matrix
    kHakenMatStart          = 126,  // ccMatOp: matrix data follows
    kHakenMatNoHilite       = 119,  // ccMatOp: ends the matrix in a configuration reply
    kHakenMatSetMute        = 122,  // ccMatOp, after ccRow and ccCol
    kHakenMatClrMute        = 123,
    kHakenMatW              = 45,   // ccMatVal: the predefined W formula (gated)
    kHakenMatDec            = 49,   // ccMatVal: a decimal constant, its digits in ccMatDecHi/Lo first
    kHakenMatOne            = 50,   // ccMatVal: the constant 1
    kHakenMatMuted          = 64,   // ccMatVal bit: the point is disabled
};

// Rows and columns of the matrix (HakenMidi.h's ccRow and ccCol values)
enum {
    kHakenRowNoise     = 0,
    kHakenRowOscFil1   = 1,
    kHakenRowBankA     = 6,
    kHakenRowBankB     = 7,
    kHakenRowBankC     = 8,
    kHakenRowDirect1   = 13,
    kHakenRowMultiply  = 16,
    kHakenColBankA1    = 27,        // a bank's 8 columns; Bank B starts at 35
    kHakenColBankB1    = 35,
    kHakenColBankC1    = 43,        // SummedDelay: In, D, T1..T4, Hold
    kHakenColSL        = 0,
    kHakenColSR        = 1,
    kHakenColOscFilIn1 = 12,
    kHakenColSgF1      = 51,        // SG n's F and T columns are 51 + 2(n-1), +1        // bank n's In, F and B columns are 12 + 3(n-1), +1, +2
};

// Osc/Filter bank types for the s_Mat_Poke OscFilTyp ids (72..76)
enum {
    kHakenOscDsf       = 0,
    kHakenOscIntDsf    = 1,
    kHakenOscJenny     = 2,
    kHakenOscPhaseGen  = 3,
    kHakenOscNoise     = 4,
    kHakenFilLowPass   = 5,
    kHakenFilHighPass  = 6,
    kHakenFilBandPass  = 7,
    kHakenFilNotch     = 8,
    kHakenFilAllPass   = 9,
    kHakenFilLowShelf  = 10,
    kHakenFilHighShelf = 11,
    kHakenFilLowPass1  = 12,
    kHakenFilHighPass1 = 13,
    kHakenOscPwm       = 18,
    kHakenFilLadder    = 19,        // OscFilOpt 0 transistor, 1 diode
};

// s_Mat_Poke ids and values for the multipurpose banks
enum {
    kHakenMatPokeBankA      = 91,
    kHakenMatPokeBankB      = 92,
    kHakenMatPokeBankParamB = 98,   // WaveBank: the wave
    kHakenMatPokeBankParamA = 99,
    kHakenMatPokeBankC      = 93,
    kHakenMatPokeTimeSel    = 105,  // delay memory: 50 ms x 2^n
    kHakenBankCSummedDelay  = 1,
    kHakenBankWaveBank      = 5,
};

#define HAKEN_MAT_POKE_OSCFIL_TYPE(bank)    (72 + (bank) - 1)
#define HAKEN_MAT_POKE_OSCFIL_OPT(bank)     (77 + (bank) - 1)
#define HAKEN_SG_F_COLUMN(sg)               (kHakenColSgF1 + (2 * ((sg) - 1)))
#define HAKEN_SG_T_COLUMN(sg)               (HAKEN_SG_F_COLUMN(sg) + 1)
#define HAKEN_MAT_POKE_SG_TYPE(sg)          (100 + (sg) - 1)
#define HAKEN_SG_SINGLE_CYCLE    (1)
#define HAKEN_OSCFIL_IN_COLUMN(bank)        (kHakenColOscFilIn1 + (3 * ((bank) - 1)))
#define HAKEN_OSCFIL_F_COLUMN(bank)         (HAKEN_OSCFIL_IN_COLUMN(bank) + 1)
#define HAKEN_OSCFIL_B_COLUMN(bank)         (HAKEN_OSCFIL_IN_COLUMN(bank) + 2)

#define HAKEN_MESSAGE_MAX    (4096)

// A batch of MIDI bytes to send in one go
typedef struct {
    uint8_t  bytes[HAKEN_MESSAGE_MAX];
    uint32_t length;
} tHakenMessage;

typedef struct {
    uint8_t id;
    uint8_t value;
} tHakenPoke;

void haken_message_clear(tHakenMessage * m);
void haken_cc(tHakenMessage * m, uint8_t channel, uint8_t cc, uint8_t value);
void haken_program(tHakenMessage * m, uint8_t channel, uint8_t program);   // notes §7
void haken_stream_pair(tHakenMessage * m, uint8_t a, uint8_t b);
void haken_pokes(tHakenMessage * m, uint8_t stream, const tHakenPoke * pokes, uint32_t count);
void haken_text_stream(tHakenMessage * m, uint8_t stream, const char * text);
// notes §8: one "key=value" of a preset's text, and that text with it changed
bool haken_text_field(const char * text, const char * key, char * out, size_t size);
void haken_text_with(const char * text, const char * key, const char * value, char * out, size_t size);
void haken_matrix_cell(tHakenMessage * m, uint8_t row, uint8_t column, uint8_t value);
void haken_matrix_decimal(tHakenMessage * m, uint8_t row, uint8_t column, uint16_t digits);   // .0001 .. .9999
void haken_matrix_mute(tHakenMessage * m, uint8_t row, uint8_t column, bool muted);
void haken_formula(tHakenMessage * m, uint8_t formula, const tHakenPoke * overrides, uint32_t count);
void haken_formula_fresh(uint8_t values[128]);                                      // a formula as the instrument starts one
void haken_formula_poke(tHakenMessage * m, uint8_t formula, uint8_t id, uint8_t value);
uint32_t haken_formula_differences(const uint8_t values[128]);                      // ids away from a fresh formula
bool haken_formula_as_written(uint8_t formula, const uint8_t reply[128]);           // true too if never written here
void haken_formula_resend(tHakenMessage * m, uint8_t formula);
void haken_formula_counts(uint32_t * formulas, uint32_t * pairs, uint32_t * whole); // written so far; ids in one
void haken_formula_skip_unchanged(bool skip);                                       // notes §4: leave out formulas as last written
void haken_macro(tHakenMessage * m, uint32_t macro, double value);

// Macros are numbered as HakenMidi.h does: 1..6 are i..vi, 7..90 are m7..m90. idSWMacr counts from 0.
#define HAKEN_MACRO_SELECT(macro)    ((uint8_t)((macro) - 1))

#ifdef __cplusplus
}
#endif

#endif // __HAKEN_PROTOCOL_H__
