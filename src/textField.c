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

// Notes: Docs/code-notes/textField.c.md - "// notes §k" refers there.

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include <GLFW/glfw3.h>
#pragma clang diagnostic pop

#include <stdio.h>
#include <string.h>

#include "textField.h"
#include "synthlibWindow.h"

void text_field_begin(tTextField * f, const char * text, uint32_t most) {
    f->most  = (most < TEXT_FIELD_MAX) ? most : TEXT_FIELD_MAX;
    snprintf(f->text, (size_t)f->most + 1, "%s", text);
    f->caret = (uint32_t)strlen(f->text);
    f->all   = f->caret > 0;
}

static void drop(tTextField * f, uint32_t from, uint32_t to) {
    memmove(&f->text[from], &f->text[to], strlen(&f->text[to]) + 1);
    f->caret = from;
}

static void drop_selected(tTextField * f) {
    if (f->all) {
        drop(f, 0, (uint32_t)strlen(f->text));
    }
    f->all = false;
}

// notes §1: what the instrument and the glyphs both hold
bool text_field_char(tTextField * f, unsigned int codepoint) {
    size_t length;

    if ((codepoint < ' ') || (codepoint > '~')) {
        return false;
    }
    drop_selected(f);
    length = strlen(f->text);

    if (length < f->most) {
        memmove(&f->text[f->caret + 1], &f->text[f->caret], length - f->caret + 1);
        f->text[f->caret++] = (char)codepoint;
    }
    return true;
}

tTextKey text_field_key(tTextField * f, int key, int mods) {
    uint32_t     length = (uint32_t)strlen(f->text);
    const char * pasted;

    if (mods & (GLFW_MOD_SUPER | GLFW_MOD_CONTROL)) {
        switch (key) {
            case GLFW_KEY_V:
                pasted = glfwGetClipboardString((GLFWwindow *)synthlib_window());

                while ((pasted != NULL) && (*pasted != '\0')) {
                    (void)text_field_char(f, (unsigned char)*pasted++);
                }
                break;

            case GLFW_KEY_C:
                glfwSetClipboardString((GLFWwindow *)synthlib_window(), f->text);
                break;

            case GLFW_KEY_A:
                f->all = length > 0;
                break;

            default:
                break;
        }
        return eTextUsed;    // nothing else is to act while a name is typed
    }

    switch (key) {
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            return eTextDone;

        case GLFW_KEY_ESCAPE:
            return eTextGivenUp;

        case GLFW_KEY_BACKSPACE:

            if (f->all) {
                drop_selected(f);
            } else if (f->caret > 0) {
                drop(f, f->caret - 1, f->caret);
            }
            break;

        case GLFW_KEY_DELETE:

            if (f->all) {
                drop_selected(f);
            } else if (f->caret < length) {
                drop(f, f->caret, f->caret + 1);
            }
            break;

        case GLFW_KEY_LEFT:
            f->caret = f->all ? 0 : ((f->caret > 0) ? (f->caret - 1) : 0);
            break;

        case GLFW_KEY_RIGHT:
            f->caret = (f->all || (f->caret >= length)) ? length : (f->caret + 1);
            break;

        case GLFW_KEY_HOME:
        case GLFW_KEY_UP:
            f->caret = 0;
            break;

        case GLFW_KEY_END:
        case GLFW_KEY_DOWN:
            f->caret = length;
            break;

        default:
            return eTextUsed;
    }
    f->all = false;
    return eTextUsed;
}
