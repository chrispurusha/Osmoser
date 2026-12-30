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
// Notes: Docs/code-notes/connections.c.md - "// notes §k" refers there.

#ifndef __CONNECTIONS_H__
#define __CONNECTIONS_H__

#include "matrixWords.h"
#include "synthlibTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

// The CONNECTIONS page: the matrix as a list of what goes into each part of the sound and where it goes (notes §1).
// It holds no sound of its own; whoever shows it lends one and takes the edits.
typedef struct {
    const tMatrixSound * (*sound)(void);
    void (*apply)(const tMwEdit * edits, int count, const char * label);
    void (*openFormula)(int formula);
    void (*chooseType)(int block, tRectangle under);                                                 // its own list of what the part can be
    void (*menu)(tRectangle under, const char *const * names, int count, void (*pick)(int index));
} tConnectionsHost;

void connections_init(const tConnectionsHost * host);
void connections_draw(tRectangle area);
bool connections_press(tCoord at);              // true: it keeps the pointer until the release
void connections_drag(tCoord at);
void connections_release(tCoord at);
void connections_show(int block);

#ifdef __cplusplus
}
#endif

#endif // __CONNECTIONS_H__
