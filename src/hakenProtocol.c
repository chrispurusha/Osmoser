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

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "hakenProtocol.h"

// notes §1: a whole formula as the instrument itself sends one, in its order
static const tHakenPoke kFormulaBase[] = {
    { 50,  0}, { 40,  0}, { 39,  0}, { 56, 0}, {100, 0}, {57, 3}, {101,  3}, {  7,  0}, {  8,   0}, { 10, 0},
    {  9,  0}, { 11,  0}, {  4,  0}, {  5, 0}, {  6, 0}, {43, 0}, { 49, 12}, { 53,  2}, { 54,  10}, { 60, 0},
    { 61, 12}, {121,  0}, {123, 12}, {125, 0}, { 41, 3}, { 1, 3}, { 85,  1}, { 27,  0}, {  2,   3}, { 55, 0},
    { 28,  0}, {  3,  3}, { 62,  2}, { 29, 0}, { 38, 0}, {66, 0}, { 67,  0}, {117,  0}, {119, 119}, {118, 0},
    {124,  1}, { 44, 60}, {112,  0}, { 12, 0}, { 68, 0}, {13, 0}, { 42,  0}, { 14,  0}, { 73,   0}, { 15, 0},
    { 45,  0}, { 16,  0}, { 75,  0}, { 17, 0}, { 46, 0}, {18, 0}, { 76,  0}, { 19,  0}, { 51,   0}, { 20, 0},
    { 77,  0}, { 21,  0}, { 52,  0}, { 22, 0}, { 78, 0}, {23, 0}, { 58,  0}, { 24,  0}, { 79,   0}, { 25, 0},
    { 59,  0}, { 26,  0}, { 80,  0}, { 63, 0}, { 96, 0}, {81, 0}, { 97,  0}, { 48, 40}, { 82,  40},
};

#define FORMULA_BASE_COUNT    (sizeof(kFormulaBase) / sizeof(kFormulaBase[0]))
#define FORMULA_SLOTS         (64)

// notes §4: every formula as last written, so a read-back can be checked against it
static uint8_t          gWritten[FORMULA_SLOTS][128];
static bool             gWrittenKnown[FORMULA_SLOTS];
static uint32_t         gFormulasSent;   // formulas and ids sent by haken_formula(), for the timing log
static uint32_t         gFormulaPairs;
static bool             gSkipUnchanged;  // notes §4: while the instrument is known to hold what was written

void haken_formula_skip_unchanged(bool skip) {
    gSkipUnchanged = skip;
}

void haken_message_clear(tHakenMessage * m) {
    m->length = 0;
}

static void put(tHakenMessage * m, uint8_t a, uint8_t b, uint8_t c) {
    if ((m->length + 3) <= HAKEN_MESSAGE_MAX) {
        m->bytes[m->length++] = a;
        m->bytes[m->length++] = b & 0x7F;
        m->bytes[m->length++] = c & 0x7F;
    }
}

void haken_cc(tHakenMessage * m, uint8_t channel, uint8_t cc, uint8_t value) {
    put(m, (uint8_t)(0xB0 | (channel & 0x0F)), cc, value);
}

// notes §7: two bytes and one that is not sent
void haken_program(tHakenMessage * m, uint8_t channel, uint8_t program) {
    put(m, (uint8_t)(0xC0 | (channel & 0x0F)), program, 0);
}

// Two stream bytes ride on one channel 16 poly pressure message
void haken_stream_pair(tHakenMessage * m, uint8_t a, uint8_t b) {
    put(m, 0xA0 | kHakenCh16, a, b);
}

void haken_pokes(tHakenMessage * m, uint8_t stream, const tHakenPoke * pokes, uint32_t count) {
    haken_cc(m, kHakenCh16, kHakenCcStream, stream);

    for (uint32_t i = 0; i < count; i++) {
        haken_stream_pair(m, pokes[i].id, pokes[i].value);
    }
}

// notes §2
void haken_text_stream(tHakenMessage * m, uint8_t stream, const char * text) {
    size_t length = strlen(text);

    haken_cc(m, kHakenCh16, kHakenCcStream, stream);

    for (size_t i = 0; i < length; i += 2) {
        haken_stream_pair(m, (uint8_t)text[i], (uint8_t)(((i + 1) < length) ? text[i + 1] : 0));
    }

    haken_cc(m, kHakenCh16, kHakenCcStream, kHakenStreamEnd);
}

// notes §8
static const char * field_at(const char * text, const char * key) {
    const char * at = text;

    while ((at = strstr(at, key)) != NULL) {
        if ((at == text) || (at[-1] == ' ') || (at[-1] == '\n')) {
            return at;
        }
        at++;
    }
    return NULL;
}

static size_t field_length(const char * at, const char * key) {   // the value's: a name ends at a space, the author at the line
    return strcspn(at + strlen(key), (strcmp(key, "A=") == 0) ? "\n" : " \n");
}

bool haken_text_field(const char * text, const char * key, char * out, size_t size) {
    const char * at = field_at(text, key);
    size_t       n;

    out[0] = '\0';

    if ((at == NULL) || (size == 0)) {
        return false;
    }
    n      = field_length(at, key);
    n      = (n < size) ? n : (size - 1);
    memcpy(out, at + strlen(key), n);
    out[n] = '\0';
    return true;
}

// notes §8: where it stands if it is there, else at the end of the names, or on a line of its own for C= and A=
void haken_text_with(const char * text, const char * key, const char * value, char * out, size_t size) {
    bool         line = (strcmp(key, "C=") == 0) || (strcmp(key, "A=") == 0);
    const char * at   = field_at(text, key);
    size_t       before, after;

    if (at != NULL) {
        before = (size_t)(at - text);
        after  = before + strlen(key) + field_length(at, key);
    } else {
        before = line ? strlen(text) : strcspn(text, "\n");
        after  = before;
    }

    if (value[0] == '\0') {                // gone, with the space or line before it
        before -= ((at != NULL) && (before > 0)) ? 1 : 0;
        snprintf(out, size, "%.*s%s", (int)before, text, text + after);
        return;
    }
    snprintf(out, size, "%.*s%s%s%s%s", (int)before, text, ((at != NULL) || (before == 0)) ? "" : (line ? "\n" : " "), key, value, text + after);
}

void haken_matrix_cell(tHakenMessage * m, uint8_t row, uint8_t column, uint8_t value) {
    haken_cc(m, kHakenCh16, kHakenCcRow, row);
    haken_cc(m, kHakenCh16, kHakenCcCol, column);
    haken_cc(m, kHakenCh16, kHakenCcMatVal, value);
}

// notes §5: the decimal's first two digits in MatDecHi, the last two in MatDecLo (left out when 00)
void haken_matrix_decimal(tHakenMessage * m, uint8_t row, uint8_t column, uint16_t digits) {
    digits = (digits > 9999) ? 9999 : digits;
    haken_cc(m, kHakenCh16, kHakenCcRow, row);
    haken_cc(m, kHakenCh16, kHakenCcCol, column);
    haken_cc(m, kHakenCh16, kHakenCcMatDecHi, (uint8_t)(digits / 100));

    if ((digits % 100) != 0) {
        haken_cc(m, kHakenCh16, kHakenCcMatDecLo, (uint8_t)(digits % 100));
    }
    haken_cc(m, kHakenCh16, kHakenCcMatVal, kHakenMatDec);
}

void haken_matrix_mute(tHakenMessage * m, uint8_t row, uint8_t column, bool muted) {
    haken_cc(m, kHakenCh16, kHakenCcRow, row);
    haken_cc(m, kHakenCh16, kHakenCcCol, column);
    haken_cc(m, kHakenCh16, kHakenCcMatOp, muted ? kHakenMatSetMute : kHakenMatClrMute);
}

// notes §1
void haken_formula(tHakenMessage * m, uint8_t formula, const tHakenPoke * overrides, uint32_t count) {
    uint8_t values[FORMULA_BASE_COUNT];
    bool    same;
    bool    partial;

    if ((formula == 0) || (formula >= FORMULA_SLOTS)) {   // a role not in the layout
        return;
    }
    partial = gSkipUnchanged && gWrittenKnown[formula];   // notes §4: only the ids that change
    same    = partial;

    for (uint32_t i = 0; i < FORMULA_BASE_COUNT; i++) {
        values[i] = kFormulaBase[i].value;

        for (uint32_t k = 0; k < count; k++) {
            if (overrides[k].id == kFormulaBase[i].id) {
                values[i] = overrides[k].value;
            }
        }

        same      = same && (values[i] == gWritten[formula][kFormulaBase[i].id]);
    }

    if (same) {                         // notes §4: nothing would change
        return;
    }
    haken_cc(m, kHakenCh16, kHakenCcFormSel, formula);
    haken_cc(m, kHakenCh16, kHakenCcStream, kHakenStreamForm);
    gFormulasSent++;

    for (uint32_t i = 0; i < FORMULA_BASE_COUNT; i++) {
        if (!partial || (values[i] != gWritten[formula][kFormulaBase[i].id])) {
            haken_stream_pair(m, kFormulaBase[i].id, values[i]);
            gFormulaPairs++;
        }
        gWritten[formula][kFormulaBase[i].id] = values[i];
    }

    gWrittenKnown[formula] = true;
}

void haken_formula_fresh(uint8_t values[128]) {
    memset(values, 0, 128);

    for (uint32_t i = 0; i < FORMULA_BASE_COUNT; i++) {
        values[kFormulaBase[i].id] = kFormulaBase[i].value;
    }
}

void haken_formula_counts(uint32_t * formulas, uint32_t * pairs, uint32_t * whole) {
    *formulas = gFormulasSent;
    *pairs    = gFormulaPairs;
    *whole    = (uint32_t)FORMULA_BASE_COUNT;
}

// notes §6: how many of a formula's ids differ from the base the instrument sends for a fresh one
uint32_t haken_formula_differences(const uint8_t values[128]) {
    uint32_t n = 0;

    for (uint32_t i = 0; i < FORMULA_BASE_COUNT; i++) {
        n += (values[kFormulaBase[i].id] != kFormulaBase[i].value) ? 1 : 0;
    }

    return n;
}

bool haken_formula_as_written(uint8_t formula, const uint8_t reply[128]) {
    if ((formula >= FORMULA_SLOTS) || !gWrittenKnown[formula]) {
        return true;
    }

    for (uint32_t i = 0; i < FORMULA_BASE_COUNT; i++) {
        if (reply[kFormulaBase[i].id] != gWritten[formula][kFormulaBase[i].id]) {
            return false;
        }
    }

    return true;
}

void haken_formula_resend(tHakenMessage * m, uint8_t formula) {
    if ((formula == 0) || (formula >= FORMULA_SLOTS) || !gWrittenKnown[formula]) {
        return;
    }
    haken_cc(m, kHakenCh16, kHakenCcFormSel, formula);
    haken_cc(m, kHakenCh16, kHakenCcStream, kHakenStreamForm);

    for (uint32_t i = 0; i < FORMULA_BASE_COUNT; i++) {
        haken_stream_pair(m, kFormulaBase[i].id, gWritten[formula][kFormulaBase[i].id]);
    }
}

// One formula id, without rewriting the rest of the formula
void haken_formula_poke(tHakenMessage * m, uint8_t formula, uint8_t id, uint8_t value) {
    if (formula == 0) {
        return;
    }
    haken_cc(m, kHakenCh16, kHakenCcFormSel, formula);
    haken_cc(m, kHakenCh16, kHakenCcStream, kHakenStreamForm);
    haken_stream_pair(m, id, value);

    if (formula < FORMULA_SLOTS) {
        gWritten[formula][id] = value;
    }
}

// notes §3
static uint8_t macro_cc(uint32_t macro) {
    if (macro <= 6) {
        return (uint8_t)(11 + macro);           // i..vi are cc12..cc17
    }

    if (macro <= 30) {
        return (uint8_t)(40 + (macro - 7));     // m7..m30 are cc40..cc63
    }
    return (uint8_t)(102 + (macro - 31));       // m31..m48 are cc102..cc119
}

void haken_macro(tHakenMessage * m, uint32_t macro, double value) {
    long word;

    if ((macro < 1) || (macro > 48)) {
        return;
    }

    if (macro <= 6) {                           // unipolar 0..1, 1.0 is 127 << 7
        value = (value < 0.0) ? 0.0 : ((value > 1.0) ? 1.0 : value);
        word  = lround(value * (127 << 7));
    } else {                                    // bipolar -1..1 about 0x2000
        value = (value < -1.0) ? -1.0 : ((value > 1.0) ? 1.0 : value);
        word  = lround(0x2000 + (value * 0x2000));
        word  = (word > 0x3FFF) ? 0x3FFF : word;
    }
    haken_cc(m, kHakenCh1, kHakenCcFracPed, (uint8_t)(word & 0x7F));
    haken_cc(m, kHakenCh1, macro_cc(macro), (uint8_t)(word >> 7));
}
