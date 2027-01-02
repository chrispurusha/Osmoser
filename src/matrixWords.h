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

#ifndef __MATRIX_WORDS_H__
#define __MATRIX_WORDS_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hakenMidi.h"

#ifdef __cplusplus
extern "C" {
#endif

// A sound's matrix put into words, and the changes a person would name (notes §1). No drawing, nothing sent.

#define MW_BLOCKS     (21)
#define MW_MUTED      (64)
#define MW_DECIMAL    (49)
#define MW_TEXT       (160)

typedef struct {
    uint8_t      cell[HAKEN_ROWS][HAKEN_COLUMNS];     // with the mute bit
    uint16_t     digits[HAKEN_ROWS][HAKEN_COLUMNS];   // a decimal's four
    uint8_t      setting[128];                        // s_Mat_Poke by id
    uint8_t      formula[HAKEN_FORMULAS][128];
    bool         known[HAKEN_FORMULAS];               // that formula has been read
    uint8_t      selected[2][6];                      // what columns 3 to 8 of Bank A and B are, for BiqBank and SineBank
    uint8_t      kinetic[2][4];                       // what columns 5 to 8 of Bank A and B are, for Kinetic
    const char * macro[7];                            // 1 to 6: the sound's own names, or NULL
} tMatrixSound;

typedef enum {
    eMwUnused = 0,
    eMwSound,     // takes a sound
    eMwOut,       // a level heard at once: gated unless told otherwise
    eMwKhz,
    eMwHz,
    eMwTrigger,
    eMwAmount
} tMwKind;

typedef struct {
    const char * symbol;     // two letters or so, for the matrix's heading
    const char * name;
    const char * unit;       // "" for none
    tMwKind      kind;
} tMwInput;

// A part of the sound: its columns are its inputs, its rows its outputs (-1: none)
typedef struct {
    int firstColumn, lastColumn;
    int firstRow, lastRow;
} tMwBlock;

typedef enum {
    eMwCell,      // a: row, b: column
    eMwSetting,   // b: id
    eMwFormula    // a: formula, its whole record in record
} tMwEditKind;

typedef struct {
    tMwEditKind     kind;
    uint8_t         a, b, value;    // a cell's value with the mute bit
    uint16_t        digits;
    const uint8_t * record;
} tMwEdit;

#define MW_EDITS    (8)

const tMwBlock * mw_block(int block);
void mw_block_name(const tMatrixSound * s, int block, char * out, size_t size);
int mw_block_of_column(int column);                                                          // -1: none
int mw_block_of_row(int row);
bool mw_block_used(const tMatrixSound * s, int block);
const tMwInput * mw_input(const tMatrixSound * s, int column);
void mw_input_name(const tMatrixSound * s, int column, char * out, size_t size);             // "Osc/Filter 2 (LP): cutoff"
void mw_row_name(const tMatrixSound * s, int row, char * out, size_t size);
void mw_formula_name(int formula, char * out, size_t size);
void mw_formula_words(const tMatrixSound * s, int formula, char * out, size_t size);         // notes §2
void mw_amount_words(const tMatrixSound * s, int row, int column, char * out, size_t size);  // what a cell multiplies by
int mw_formula_places(const tMatrixSound * s, int formula);                                  // cells that hold it
void mw_taken(const tMatrixSound * s, bool taken[HAKEN_FORMULAS]);
int mw_free_formula(const tMatrixSound * s);                                                 // notes §3; 0: none

double mw_signed(const uint8_t * record, int valueId, int negId);                            // notes §4
void mw_set_signed(int hundredths, uint8_t * value, uint8_t * negative);

// what a new connection from this row into this column starts as
uint8_t mw_first_value(const tMatrixSound * s, int row, int column, uint16_t * digits);

// notes §5: formulas ready made. mw_recipe() writes the edits for one, and the formula it took; 0: no room for it
int mw_recipes(void);
const char * mw_recipe_name(const tMatrixSound * s, int recipe);                             // NULL: not to be had in this sound
int mw_recipe(const tMatrixSound * s, int recipe, tMwEdit * edits, int * formula);

#ifdef __cplusplus
}
#endif

#endif // __MATRIX_WORDS_H__
