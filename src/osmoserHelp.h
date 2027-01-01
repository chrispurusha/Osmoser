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

#ifndef __OSMOSER_HELP_H__
#define __OSMOSER_HELP_H__

#include "matrixWords.h"
#include "synthlibTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

// The words of Osmoser's tooltips (Docs/code-notes/osmoserHelp.c.md). Each NULL where there are none.

const char * help_control(const char * section, const char * label);      // a template tab's dial or button
const char * help_tab(const char * mode, const char * page);              // page NULL: the mode's own
const char * help_button(const char * text);                              // a HAKEN page's button by what is written on it
const char * help_field(const char * box, const char * label);            // a formula's
const char * help_part(const char * type);                                // what an oscillator, filter, bank or shape of this type is
const char * help_input(const tMwInput * in);                             // what a column does with what goes into it
const char * help_row(int row);

void help_tip(tRectangle area, const char * name, const char * help);     // name over help; either may be NULL

#ifdef __cplusplus
}
#endif

#endif // __OSMOSER_HELP_H__
