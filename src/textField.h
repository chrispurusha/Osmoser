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

#ifndef __TEXT_FIELD_H__
#define __TEXT_FIELD_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// One line of text being typed. Notes: Docs/code-notes/textField.c.md

#define TEXT_FIELD_MAX    (128)

typedef struct {
    char     text[TEXT_FIELD_MAX + 1];
    uint32_t most;          // characters it may hold
    uint32_t caret;
    bool     all;           // the whole of it is selected: the next character takes its place
} tTextField;

typedef enum {
    eTextUnused = 0,
    eTextUsed,
    eTextDone,              // Return
    eTextGivenUp            // Escape
} tTextKey;

void text_field_begin(tTextField * f, const char * text, uint32_t most);
tTextKey text_field_key(tTextField * f, int key, int mods);   // GLFW's numbers
bool text_field_char(tTextField * f, unsigned int codepoint);

#ifdef __cplusplus
}
#endif

#endif // __TEXT_FIELD_H__
