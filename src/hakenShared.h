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

#ifndef __HAKEN_SHARED_H__
#define __HAKEN_SHARED_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "synthlibTypes.h"
#include "hakenMidi.h"

#ifdef __cplusplus
extern "C" {
#endif

// What hakenEditor.c lends the HAKEN mode's other pages: the sound, one way to change it, and its drawing

enum {
    PAGE_CONNECTIONS = 0,
    PAGE_MATRIX,
    PAGE_FORMULAS,
    PAGE_MASTER,
    PAGE_CONVOLVER,
    PAGE_PLAYING,
    PAGE_MIDI,
    PAGE_BANKS,
    PAGE_GRAPHS,
    PAGE_PRESETS,
    HAKEN_PAGES
};

typedef enum {              // hakenEditor.c notes §14; from eStoreMat on, a stream of pokes each
    eStoreCh1 = 0,
    eStoreGrid,
    eStoreMacro,            // 1 to 6, as 0..127
    eStoreMat,
    eStoreConv,
    eStoreKinetic,
    eStoreBiqSin,
    eStoreGraph,
    eStoreGraphO1,
    eStoreGraphO2,
    eStores
} tHakenStore;

// hakenEditor.c notes §12: a whole sound as the editor can change it - an undo step, and what a file holds
typedef struct {
    uint8_t  matrix[HAKEN_ROWS][HAKEN_COLUMNS];
    uint16_t matDec[HAKEN_ROWS][HAKEN_COLUMNS];
    uint8_t  formula[HAKEN_FORMULAS][128];
    bool     formulaRead[HAKEN_FORMULAS];
    uint8_t  stored[eStores][128];
    double   macro[HAKEN_MACROS];             // 7 to 48; the first six are in stored
    char     conText[HAKEN_TEXT_MAX];
    char     name[HAKEN_NAME_MAX];
} tHakenSound;

bool he_ch1_is_setting(uint8_t cc);           // a control of the sound's, not a pedal or half of a macro
void he_sound(tHakenSound * out);
bool he_sound_complete(void);                 // every formula in use has been read
void he_become(const tHakenSound * to);       // one undo step; sends what differs

const tHakenPreset * he_view(void);
bool he_have_view(void);
uint8_t he_store_size(tHakenStore store);
int he_get(tHakenStore store, uint8_t id);
void he_set(tHakenStore store, uint8_t id, uint8_t value);
void he_set_many(tHakenStore store, const tHakenPoke * pokes, uint32_t count);   // one undo step
void he_set_text(bool name, const char * text);                                  // the preset's name, or its text
void he_one_step_begin(void);
void he_one_step_end(void);
const char * he_macro_key(uint32_t macro);
void he_macro_label(uint32_t macro, char * out, size_t size);

typedef enum {
    eInkText = 0,
    eInkDim,
    eInkHeading,
    eInkMarked,
    eInkValue,
    eInkField,
    eInkGrid
} tHakenInk;

tRgb he_ink(tHakenInk ink);
void he_text(double x, double y, double h, tRgb colour, const char * s);
void he_text_fitted(double x, double y, double h, double width, tRgb colour, const char * s);
void he_text_centred(tRectangle r, double h, tRgb colour, const char * s);
void he_fill(tRectangle r, tRgb colour);
void he_outline(tRectangle r, tRgb colour, double thickness);
double he_button(double x, double y, double w, const char * text, bool lit, void (*act)(void));   // act NULL: greyed; the x after it
void he_draw_undo(tRectangle area);                                                               // first: it empties the page's buttons
bool he_button_press(tCoord at);
bool he_button_release(tCoord at);
void he_menu(tCoord at, const char *const * names, uint32_t count, int current, void (*pick)(uint32_t value));

#ifdef __cplusplus
}
#endif

#endif // __HAKEN_SHARED_H__
