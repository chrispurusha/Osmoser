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

// Force-included into every Windows compile by tools/do-windows: the small POSIX and OpenGL gaps MinGW leaves,
// filled here so the shared sources need no #ifdefs for them. As G2Alike's and SynthPatchLibEdit's.

#ifndef __WIN_COMPAT_H__
#define __WIN_COMPAT_H__

#include <signal.h>
#include <io.h>
#include <direct.h>

#ifndef SIGBUS
#define SIGBUS    SIGSEGV
#endif

#define mkdir(path, mode)    mkdir(path)

#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE      0x809D
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE    0x812F
#endif

// MinGW has no strsep (graphics.c's test aid uses it)
#include <string.h>

static inline char * strsep(char ** rest, const char * delimiters) {
    char * token = *rest;

    if (token != NULL) {
        char * end = token + strcspn(token, delimiters);

        *rest = (*end != '\0') ? (end + 1) : NULL;
        *end  = '\0';
    }
    return token;
}

#endif // __WIN_COMPAT_H__
