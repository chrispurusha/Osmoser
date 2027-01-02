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

// Notes: Docs/code-notes/hakenFile.c.md - "// notes §k" refers there.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hakenFile.h"
#include "hakenShared.h"
#include "alertDialog.h"
#include "fileBrowser.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"

#define SUFFIX    ".osmoser"
#define FIRST     "Osmoser sound 1"

static const char *const kStore[eStores] = {"control", "scale", "knob", "setting", "response", "kinetic", "modes", "graph", "offset1", "offset2"};
static tHakenSound       gSound;            // large: not on the stack
static tHakenSound       gOpened;

static bool is_sound_file(const char * name) {
    size_t n = strlen(name), s = strlen(SUFFIX);

    return (n > s) && (strcmp(&name[n - s], SUFFIX) == 0);
}

// notes §1: a line for each thing that is set
static bool write_sound(FILE * f, const tHakenSound * s) {
    fprintf(f, FIRST "\nname %s\n", s->name);

    for (const char * line = s->conText; *line != '\0';) {
        size_t n = strcspn(line, "\r\n");

        if (n > 0) {
            fprintf(f, "text %.*s\n", (int)n, line);
        }
        line += n;
        line += (*line != '\0') ? 1 : 0;
    }

    for (int st = 0; st < eStores; st++) {
        for (uint8_t id = 0; id < he_store_size((tHakenStore)st); id++) {
            if (((st != eStoreCh1) || he_ch1_is_setting(id)) && ((st != eStoreMacro) || (id > 0))) {
                fprintf(f, "%s %u %u\n", kStore[st], (unsigned)id, (unsigned)s->stored[st][id]);
            }
        }
    }

    for (uint32_t n = 7; n < HAKEN_MACROS; n++) {
        fprintf(f, "macro %u %.5f\n", (unsigned)n, s->macro[n]);
    }

    for (uint32_t i = 1; i < HAKEN_FORMULAS; i++) {
        if (s->formulaRead[i]) {
            fprintf(f, "formula %u", (unsigned)i);

            for (uint32_t id = 0; id < 128; id++) {
                fprintf(f, " %u", (unsigned)s->formula[i][id]);
            }

            fprintf(f, "\n");
        }
    }

    for (uint32_t r = 0; r < HAKEN_ROWS; r++) {
        for (uint32_t c = 0; c < HAKEN_COLUMNS; c++) {
            if (s->matrix[r][c] != 0) {
                fprintf(f, "cell %u %u %u %u\n", (unsigned)r, (unsigned)c, (unsigned)s->matrix[r][c], (unsigned)s->matDec[r][c]);
            }
        }
    }

    return ferror(f) == 0;
}

static bool read_formula(tHakenSound * s, const char * at) {
    char *        end;
    unsigned long f = strtoul(at, &end, 10);

    if ((f < 1) || (f >= HAKEN_FORMULAS)) {
        return false;
    }

    for (uint32_t id = 0; id < 128; id++) {
        unsigned long v = strtoul(end, &end, 10);

        s->formula[f][id] = (uint8_t)(v & 0x7F);
    }

    s->formulaRead[f] = true;
    return true;
}

// notes §1: a line not known is passed over; what the file does not say stays as the sound has it, but for the matrix
static bool read_sound(FILE * f, tHakenSound * s) {
    char   line[1024], word[16];
    size_t text = 0;

    if ((fgets(line, sizeof(line), f) == NULL) || (strncmp(line, FIRST, strlen(FIRST)) != 0)) {
        return false;
    }
    memset(s->matrix, 0, sizeof(s->matrix));
    memset(s->matDec, 0, sizeof(s->matDec));
    memset(s->formulaRead, 0, sizeof(s->formulaRead));
    s->conText[0] = '\0';

    while (fgets(line, sizeof(line), f) != NULL) {
        unsigned     a = 0, b = 0, c = 0, d = 0;
        double       value;
        int          used = 0;

        line[strcspn(line, "\r\n")] = '\0';

        if (sscanf(line, "%15s %n", word, &used) != 1) {
            continue;
        }
        const char * rest = &line[used];

        if (strcmp(word, "name") == 0) {
            snprintf(s->name, sizeof(s->name), "%s", rest);
        } else if (strcmp(word, "text") == 0) {
            if (text < (sizeof(s->conText) - 1)) {
                text += (size_t)snprintf(&s->conText[text], sizeof(s->conText) - text, "%s%s", (text > 0) ? "\n" : "", rest);
            }
        } else if (strcmp(word, "formula") == 0) {
            (void)read_formula(s, rest);
        } else if (strcmp(word, "cell") == 0) {
            if ((sscanf(rest, "%u %u %u %u", &a, &b, &c, &d) == 4) && (a < HAKEN_ROWS) && (b < HAKEN_COLUMNS) && (c < 128) && (d < 10000)) {
                s->matrix[a][b] = (uint8_t)c;
                s->matDec[a][b] = (uint16_t)d;
            }
        } else if (strcmp(word, "macro") == 0) {
            if ((sscanf(rest, "%u %lf", &a, &value) == 2) && (a >= 7) && (a < HAKEN_MACROS) && (value >= -1.0) && (value <= 1.0)) {
                s->macro[a] = value;
            }
        } else {
            for (int st = 0; st < eStores; st++) {
                if ((strcmp(word, kStore[st]) == 0) && (sscanf(rest, "%u %u", &a, &b) == 2) && (a < he_store_size((tHakenStore)st)) && (b < 128)) {
                    s->stored[st][a] = (uint8_t)b;
                }
            }
        }
    }
    return ferror(f) == 0;
}

static void failed(const char * what, const char * path) {
    char text[1200];

    snprintf(text, sizeof(text), "%s: %s", what, path);
    show_alert("Sound file", text);
}

static void on_save(const char * path) {
    char   full[1024];
    FILE * f;

    if (path == NULL) {
        return;
    }
    snprintf(full, sizeof(full), "%s%s", path, is_sound_file(path) ? "" : SUFFIX);
    f = fopen(full, "w");

    bool   written = (f != NULL) && write_sound(f, &gSound);

    if (((f != NULL) && (fclose(f) != 0)) || !written) {
        failed("This could not be saved", full);
    }
}

static void on_open(const char * path) {
    FILE * f;

    if (path == NULL) {
        return;
    }

    if (!he_have_view()) {
        show_alert("Sound file", "The instrument has not been read yet, so there is nowhere to put the sound.");
        return;
    }
    f = fopen(path, "r");
    he_sound(&gOpened);

    if ((f == NULL) || !read_sound(f, &gOpened)) {
        failed("This is not a sound Osmoser can read", path);
    } else {
        he_become(&gOpened);
    }

    if (f != NULL) {
        fclose(f);
    }
}

void haken_file_open(void) {
    set_file_browser_filter(is_sound_file);
    open_file_browser_read(on_open);
}

void haken_file_save(void) {
    char name[HAKEN_NAME_MAX + 16];

    if (!he_sound_complete()) {            // notes §2
        show_alert("Sound file", he_have_view() ? "The sound's formulas are still being read from the instrument. Try again in a moment."
                   : "The instrument has not been read yet, so there is no sound to save.");
        return;
    }
    he_sound(&gSound);
    snprintf(name, sizeof(name), "%s" SUFFIX, (gSound.name[0] != '\0') ? gSound.name : "Sound");

    for (char * c = name; *c != '\0'; c++) {
        *c = ((*c == '/') || (*c == ':') || (*c == '\\')) ? '-' : *c;
    }

    set_file_browser_filter(is_sound_file);
    open_file_browser_write(on_save, name);
}
