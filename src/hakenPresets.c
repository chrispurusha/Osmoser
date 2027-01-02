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

// Notes: Docs/code-notes/hakenPresets.c.md - "// notes §k" refers there.

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include <GLFW/glfw3.h>
#pragma clang diagnostic pop

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hakenPresets.h"
#include "hakenShared.h"
#include "osmoserHelp.h"
#include "textField.h"
#include "alertDialog.h"
#include "contextMenu.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "geometry.h"
#include "utilsGraphics.h"

#define COUNT(a)    ((uint32_t)(sizeof(a) / sizeof((a)[0])))
#define BANK              (16)            // the instrument's own banks of user presets, and a column here
#define COLUMNS           (4)
#define LIST_W            (640.0)
#define ROW_H             (18.0)
#define LIST_TOP          (48.0)          // below the buttons and the columns' headings
#define TEXT_H            (10.0)
#define SIDE_GAP          (20.0)
#define FIELD_H           (15.0)
#define NAME_LENGTH       (20)            // notes §3: as many as fit before ".16"
#define MACRO_LENGTH      (16)
#define DOUBLE_CLICK_S    (0.4)

// ---------------------------------------------------------------------------------------------------------------
// Category tags (HakenMidi.h's list), in its groups

typedef struct {
    const char * tag;
    const char * name;
} tTag;

static const tTag kType[]      = {
    {"CL", "Classic"         }, {"CV", "Control voltage"}, {"DO", "Drone"  }, {"KY", "Keyboard"}, {"MD", "MIDI" }, {"PE", "Percussion"}, {"PR", "Processor"},
    {"PT", "Tuned percussion"}, {"ST", "Strings"        }, {"UT", "Utility"}, {"VO", "Vocal"   }, {"WI", "Winds"}, {"OT", "Other"     },
};
static const tTag kKind[]      = {
    {"AT", "Atonal"}, {"BA", "Bass"}, {"BO", "Bowed"  }, {"BR", "Brass"      }, {"DP", "Demo"       }, {"EP", "Electric piano"}, {"FL", "Flute"}, {"LE", "Lead"},
    {"OR", "Organ" }, {"PA", "Pad" }, {"PL", "Plucked"}, {"RD", "Double reed"}, {"RS", "Single reed"}, {"SU", "Struck"        },
};
static const tTag kCharacter[] = {
    {"AC", "Acoustic"}, {"AG", "Aggressive"}, {"AI", "Airy"     }, {"AN", "Analog"   }, {"BG", "Big"        }, {"BI", "Bright"      }, {"CH", "Chords"  }, {"CN", "Clean"   },
    {"DA", "Dark"    }, {"DI", "Digital"   }, {"DT", "Distorted"}, {"DY", "Dry"      }, {"EC", "Echo"       }, {"EL", "Electric"    }, {"EN", "Ensemble"}, {"EV", "Evolving"},
    {"FM", "FM"      }, {"HY", "Hybrid"    }, {"IC", "Icy"      }, {"IN", "Intimate" }, {"LF", "Lo-fi"      }, {"LP", "Looping"     }, {"LY", "Layered" }, {"MO", "Morphing"},
    {"MT", "Metallic"}, {"NA", "Nature"    }, {"NO", "Noise"    }, {"RN", "Random"   }, {"RV", "Reverberant"}, {"SD", "Sound design"}, {"SE", "Stereo"  },
    {"SH", "Shaking" }, {"SI", "Simple"    }, {"SO", "Soft"     }, {"SR", "Strumming"}, {"SY", "Synthetic"  }, {"WA", "Warm"        }, {"WO", "Woody"   },
};
static const tTag kUses[]      = {
    {"AD", "Additive"        }, {"BB", "BiqBank"         }, {"BH", "BiqGraph"      }, {"BM", "BiqMouth"  }, {"CM", "Cutoff modulation"}, {"DF", "Formula delay"},
    {"DM", "Micro delay"     }, {"DS", "Summed delay"    }, {"DV", "Voice delay"   }, {"EM", "MIDI clock"}, {"HM", "HarMan"           }, {"KI", "Kinetic"      },{"MM", "ModMan"},
    {"OJ", "Jenny oscillator"}, {"OP", "Phase oscillator"}, {"OS", "DSF oscillator"}, {"SB", "SineBank"  }, {"SS", "SineSpray"        }, {"WB", "WaveBank"     },
    {"C1", "Channel 1"       }, {"MI", "Mono interval"   }, {"PO", "Portamento"    }, {"RO", "Rounding"  }, {"SP", "Split voice"      }, {"SV", "Single voice" },
    {"TA", "Touch area"      },
};
static const struct {
    const char * title;
    const tTag * tags;
    uint32_t     count;
}                 kGroups[]    = {
    {"TYPE",      kType,      COUNT(kType)     },
    {"KIND",      kKind,      COUNT(kKind)     },
    {"CHARACTER", kCharacter, COUNT(kCharacter)},
    {"USES",      kUses,      COUNT(kUses)     },
};

static bool has_tag(const char * tags, const char * tag) {   // "CL_PA_BG", or the same with spaces
    for (const char * at = tags; (at = strstr(at, tag)) != NULL; at++) {
        if (((at == tags) || !isalnum((unsigned char)at[-1])) && !isalnum((unsigned char)at[2])) {
            return true;
        }
    }

    return false;
}

static void tag_words(const char * tags, char * out, size_t size) {   // in words, in the groups' order
    size_t n = 0;

    out[0] = '\0';

    for (uint32_t g = 0; g < COUNT(kGroups); g++) {
        for (uint32_t i = 0; i < kGroups[g].count; i++) {
            if (has_tag(tags, kGroups[g].tags[i].tag) && (n < size)) {
                n += (size_t)snprintf(&out[n], size - n, "%s%s", (n > 0) ? ", " : "", kGroups[g].tags[i].name);
            }
        }
    }
}

static void plain(const char * name, char * out, size_t size) {   // without the ".14" a stored one carries
    snprintf(out, size, "%s", name);

    char * dot = strrchr(out, '.');

    if ((dot != NULL) && isdigit((unsigned char)dot[1]) && (strspn(&dot[1], "0123456789 ") == strlen(&dot[1]))) {
        *dot = '\0';
    }

    for (size_t n = strlen(out); (n > 0) && (out[n - 1] == ' '); n--) {
        out[n - 1] = '\0';
    }
}

static void plain_name(char * out, size_t size) {
    plain(he_view()->name, out, size);
}

// ---------------------------------------------------------------------------------------------------------------
// The lists (notes §1)

static tHakenListed gUser[HAKEN_LIST_USER];
static tHakenListed gFactory[HAKEN_LIST_SYSTEM];
static uint32_t     gUserCount, gFactoryCount;
static bool         gAskedUser, gAskedFactory;
static uint32_t     gListSerial;
static bool         gFactoryShown;
static uint16_t     gShown[HAKEN_LIST_SYSTEM];       // what the search and the category leave
static uint32_t     gShownCount;
static uint32_t     gFirstColumn;
static int          gChosen = -1;                    // within the list shown
static const tTag * gCategory;                       // NULL: all
static double       gLastClickAt;
static tRectangle   gListRect;

// ---------------------------------------------------------------------------------------------------------------
// The fields typed in

enum {
    FIELD_SEARCH = 0,
    FIELD_NAME,
    FIELD_MACRO,                 // i to vi
    FIELD_AUTHOR = FIELD_MACRO + 6,
    FIELDS
};

static tTextField   gField;
static int          gTyping = -1;
static char         gSearch[40];
static tRectangle   gFieldRect[FIELDS];

static const tHakenListed * list(uint32_t i) {
    return gFactoryShown ? &gFactory[i] : &gUser[i];
}

static bool contains(const char * text, const char * part) {
    size_t n = strlen(part);

    for ( ; *text != '\0'; text++) {
        size_t i = 0;

        while ((i < n) && (tolower((unsigned char)text[i]) == tolower((unsigned char)part[i]))) {
            i++;
        }

        if (i == n) {
            return true;
        }
    }

    return n == 0;
}

static void filter(void) {
    uint32_t     count   = gFactoryShown ? gFactoryCount : gUserCount;
    const char * search  = (gTyping == FIELD_SEARCH) ? gField.text : gSearch;

    gShownCount  = 0;

    for (uint32_t i = 0; i < count; i++) {
        bool wanted = contains(list(i)->name, search) && ((gCategory == NULL) || has_tag(list(i)->tags, gCategory->tag));

        if (wanted) {
            gShown[gShownCount++] = (uint16_t)i;
        }
    }

    uint32_t     columns = (gShownCount + BANK - 1) / BANK;
    uint32_t     last    = (columns > COLUMNS) ? (columns - COLUMNS) : 0;

    gFirstColumn = (gFirstColumn > last) ? last : gFirstColumn;
    synthlib_request_redraw();
}

static bool whole_list(void) {           // not searched: the columns are the instrument's banks
    return (gShownCount == (gFactoryShown ? gFactoryCount : gUserCount)) && !gFactoryShown;
}

static void ask(bool factory) {
    if (haken_midi_device().connected && !haken_midi_listing()) {
        haken_midi_request_list(factory);

        if (factory) {
            gAskedFactory = true;
        } else {
            gAskedUser = true;
        }
    }
}

void haken_presets_tick(void) {
    static bool wasConnected;
    bool        connected = haken_midi_device().connected;

    if (connected != wasConnected) {     // another instrument, or the same one back: read again when next shown
        wasConnected  = connected;
        gAskedUser    = false;
        gAskedFactory = false;
    }

    if ((panel_page() == PAGE_PRESETS) && (panel_mode() == 0) && he_have_view() && !(gFactoryShown ? gAskedFactory : gAskedUser)) {
        ask(gFactoryShown);
    }

    if (haken_midi_list_serial() != gListSerial) {
        gListSerial   = haken_midi_list_serial();
        gUserCount    = haken_midi_list(false, gUser, HAKEN_LIST_USER);
        gFactoryCount = haken_midi_list(true, gFactory, HAKEN_LIST_SYSTEM);

        for (uint32_t i = 0; i < gUserCount; i++) {
            char name[HAKEN_NAME_MAX];

            plain(gUser[i].name, name, sizeof(name));
            snprintf(gUser[i].name, sizeof(gUser[i].name), "%s", name);
        }

        filter();
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The sound's name, macro names and tags

static void field_value(int field, char * out, size_t size) {
    if (field == FIELD_SEARCH) {
        snprintf(out, size, "%s", gSearch);
    } else if (field == FIELD_NAME) {
        plain_name(out, size);
    } else if (field == FIELD_AUTHOR) {
        haken_text_field(he_view()->conText, "A=", out, size);
    } else {
        he_macro_label((uint32_t)(field - FIELD_MACRO) + 1, out, size);
    }
}

// notes §2: "EnvAmt_envelope_amount" - what the instrument's screen has room for, then the whole
static void set_macro_name(uint32_t macro, const char * name) {
    char value[64] = "", text[HAKEN_TEXT_MAX];
    int  word = (int)strcspn(name, " ");

    if (name[0] != '\0') {
        snprintf(value, sizeof(value), "%.*s_%s", (word > 10) ? 10 : word, name, name);
    }

    for (char * c = value; *c != '\0'; c++) {
        *c = ((*c == ' ') || (*c == '=')) ? '_' : *c;
    }

    haken_text_with(he_view()->conText, he_macro_key(macro), value, text, sizeof(text));
    he_set_text(false, text);
}

static void finish_typing(bool keep) {
    char text[HAKEN_TEXT_MAX], now[TEXT_FIELD_MAX + 1];
    int  field = gTyping;

    if (field < 0) {
        return;
    }
    gTyping = -1;
    field_value(field, now, sizeof(now));

    if (field == FIELD_SEARCH) {
        snprintf(gSearch, sizeof(gSearch), "%s", keep ? gField.text : "");
        filter();
    } else if (keep && he_have_view() && (strcmp(gField.text, now) != 0)) {
        if (field == FIELD_NAME) {
            he_set_text(true, gField.text);
        } else if (field == FIELD_AUTHOR) {
            haken_text_with(he_view()->conText, "A=", gField.text, text, sizeof(text));
            he_set_text(false, text);
        } else {
            set_macro_name((uint32_t)(field - FIELD_MACRO) + 1, gField.text);
        }
    }
    synthlib_request_redraw();
}

static void start_typing(int field) {
    static const uint8_t kMost[FIELDS] = {24, NAME_LENGTH, MACRO_LENGTH, MACRO_LENGTH, MACRO_LENGTH, MACRO_LENGTH, MACRO_LENGTH, MACRO_LENGTH, 32};
    char                 text[TEXT_FIELD_MAX + 1];

    finish_typing(true);

    if ((field != FIELD_SEARCH) && !he_have_view()) {
        return;
    }
    field_value(field, text, sizeof(text));
    text_field_begin(&gField, text, kMost[field]);
    gTyping = field;
}

static const tTag * gMenuTags;
static const char * gTagNames[64];
static char         gTagText[64][32];

static void pick_tag(uint32_t i) {
    char         tags[64], text[HAKEN_TEXT_MAX];
    size_t       n   = 0;
    const char * tag = gMenuTags[i].tag;

    haken_text_field(he_view()->conText, "C=", tags, sizeof(tags));

    if (has_tag(tags, tag)) {                     // taken out, with the "_" that parted it
        char kept[64] = "";

        for (const char * at = tags; *at != '\0';) {
            size_t length = strcspn(at, "_ ");

            if ((length > 0) && !((length == 2) && (strncmp(at, tag, 2) == 0)) && (n < sizeof(kept))) {
                n += (size_t)snprintf(&kept[n], sizeof(kept) - n, "%s%.*s", (n > 0) ? "_" : "", (int)length, at);
            }
            at += length;
            at += (*at != '\0') ? 1 : 0;
        }

        snprintf(tags, sizeof(tags), "%s", kept);
    } else {
        n = strlen(tags);
        snprintf(&tags[n], sizeof(tags) - n, "%s%s", (n > 0) ? "_" : "", tag);
    }
    haken_text_with(he_view()->conText, "C=", tags, text, sizeof(text));
    he_set_text(false, text);
}

static tCoord gTagMenuAt;

static void open_tags(uint32_t group) {
    char tags[64];

    haken_text_field(he_view()->conText, "C=", tags, sizeof(tags));
    gMenuTags = kGroups[group].tags;

    for (uint32_t i = 0; i < kGroups[group].count; i++) {
        snprintf(gTagText[i], sizeof(gTagText[i]), "%s%s", has_tag(tags, gMenuTags[i].tag) ? "* " : "", gMenuTags[i].name);
        gTagNames[i] = gTagText[i];
    }

    he_menu(gTagMenuAt, gTagNames, kGroups[group].count, -1, pick_tag);
}

static void act_tags_0(void) {
    open_tags(0);
}

static void act_tags_1(void) {
    open_tags(1);
}

static void act_tags_2(void) {
    open_tags(2);
}

static void act_tags_3(void) {
    open_tags(3);
}

static void(*const kTagActs[])(void) = {act_tags_0, act_tags_1, act_tags_2, act_tags_3};

// ---------------------------------------------------------------------------------------------------------------
// Buttons

static void show_list(bool factory) {
    finish_typing(true);
    gFactoryShown = factory;
    gFirstColumn  = 0;
    gChosen       = -1;
    filter();
}

static void act_user(void) {
    show_list(false);
}

static void act_factory(void) {
    show_list(true);
}

static void act_again(void) {
    ask(gFactoryShown);
}

static tCoord gCategoryMenuAt;

static void pick_category(uint32_t i) {
    uint32_t at = 1;

    gCategory    = NULL;

    for (uint32_t g = 0; g < 2; g++) {
        for (uint32_t k = 0; k < kGroups[g].count; k++) {
            gCategory = (at++ == i) ? &kGroups[g].tags[k] : gCategory;
        }
    }

    gFirstColumn = 0;
    gChosen      = -1;
    filter();
}

static void act_category(void) {
    uint32_t n = 0, now = 0;

    gTagNames[n++] = "All";

    for (uint32_t g = 0; g < 2; g++) {
        for (uint32_t k = 0; k < kGroups[g].count; k++) {
            now            = (gCategory == &kGroups[g].tags[k]) ? n : now;
            gTagNames[n++] = kGroups[g].tags[k].name;
        }
    }

    he_menu(gCategoryMenuAt, gTagNames, n, (int)now, pick_category);
}

static void page(int by) {
    int first = (int)gFirstColumn + by;

    gFirstColumn = (uint32_t)((first < 0) ? 0 : first);
    filter();
}

static void act_back(void) {
    page(-COLUMNS);
}

static void act_on(void) {
    page(COLUMNS);
}

// notes §3: a preset is chosen as the instrument's own menus do, and takes the edit buffer's place
static void act_load(void) {
    tHakenMessage        m;
    const tHakenListed * p;

    if ((gChosen < 0) || ((uint32_t)gChosen >= (gFactoryShown ? gFactoryCount : gUserCount))) {
        return;
    }
    p = list((uint32_t)gChosen);
    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcBankH, p->bankH);
    haken_cc(&m, kHakenCh16, kHakenCcBankL, p->bankL);
    haken_program(&m, kHakenCh16, p->program);
    haken_midi_send(&m);
    haken_midi_request_config();
}

static uint32_t gStoreSlot;

static void store_confirmed(bool confirmed) {      // notes §3: the only thing here that writes to its memory
    tHakenMessage m;
    char          name[HAKEN_NAME_MAX], full[HAKEN_NAME_MAX + 8];

    if (!confirmed) {
        return;
    }
    plain_name(name, sizeof(name));
    snprintf(full, sizeof(full), "%.*s.%u", NAME_LENGTH, name, (unsigned)((gStoreSlot % BANK) + 1));
    haken_message_clear(&m);
    haken_text_stream(&m, kHakenStreamName, full);
    haken_cc(&m, kHakenCh16, kHakenCcBankH, 0);
    haken_cc(&m, kHakenCh16, kHakenCcBankL, 0);
    haken_cc(&m, kHakenCh16, kHakenCcStore, (uint8_t)gStoreSlot);
    haken_program(&m, kHakenCh16, (uint8_t)gStoreSlot);
    haken_midi_send(&m);
    haken_midi_request_config();
    gAskedUser = false;                            // its new name comes with the list
}

static void act_store(void) {
    char name[HAKEN_NAME_MAX], text[256];

    finish_typing(true);
    plain_name(name, sizeof(name));
    gStoreSlot = (uint32_t)gChosen;
    snprintf(text, sizeof(text), "Store \"%s\" in the instrument at bank %u, preset %u, in place of \"%s\"? What is there now is lost.", name,
             (unsigned)((gStoreSlot / BANK) + 1), (unsigned)((gStoreSlot % BANK) + 1), gUser[gStoreSlot].name);
    show_confirm("Store in the instrument?", text, "Store", store_confirmed);
}

// ---------------------------------------------------------------------------------------------------------------
// Drawing

static void draw_field(int field, double x, double y, double w, const char * label, double labelW) {
    tRectangle r      = {{x + labelW, y}, {w - labelW, FIELD_H}};
    char       text[TEXT_FIELD_MAX + 1];
    bool       typing = gTyping == field;

    gFieldRect[field] = r;
    he_text(x, y + 3.0, TEXT_H - 1.0, he_ink(eInkDim), label);
    he_fill(r, he_ink(eInkField));

    if (typing) {
        snprintf(text, sizeof(text), "%s", gField.text);
    } else {
        field_value(field, text, sizeof(text));
    }

    if (typing && gField.all) {
        he_fill((tRectangle){{x + labelW + 3.0, y + 2.0}, {get_text_width(text, TEXT_H, eNoCache) + 2.0, FIELD_H - 4.0}}, he_ink(eInkGrid));
    }
    he_text_fitted(x + labelW + 4.0, y + 2.5, TEXT_H, w - labelW - 8.0, he_ink((text[0] != '\0') ? eInkText : eInkDim), text);

    if (typing) {
        char before[TEXT_FIELD_MAX + 1];

        snprintf(before, sizeof(before), "%.*s", (int)gField.caret, gField.text);
        he_fill((tRectangle){{x + labelW + 4.0 + get_text_width(before, TEXT_H, eNoCache), y + 2.0}, {1.0, FIELD_H - 4.0}}, he_ink(eInkMarked));
    }
    he_outline(r, he_ink(typing ? eInkMarked : eInkGrid), 1.0);
    help_tip(r, label, help_field("PRESETS", label));
}

static bool is_playing(uint32_t i) {        // the preset the sound came from, by its name
    char name[HAKEN_NAME_MAX];

    plain_name(name, sizeof(name));
    return (name[0] != '\0') && (strcmp(name, list(i)->name) == 0);
}

static void draw_list(tRectangle area) {
    double columnW = LIST_W / COLUMNS;
    char   text[80];

    gListRect = (tRectangle){{
                                 area.coord.x, area.coord.y + LIST_TOP
                             }, {
                                 LIST_W, BANK * ROW_H
                             }
    };

    for (uint32_t c = 0; c < COLUMNS; c++) {
        double x = area.coord.x + (c * columnW);

        if (whole_list() && (((gFirstColumn + c) * BANK) < gShownCount)) {
            snprintf(text, sizeof(text), "BANK %u", (unsigned)(gFirstColumn + c + 1));
            he_text(x + 4.0, area.coord.y + LIST_TOP - 14.0, TEXT_H - 1.0, he_ink(eInkHeading), text);
        }

        for (uint32_t r = 0; r < BANK; r++) {
            uint32_t   k    = ((gFirstColumn + c) * BANK) + r;
            tRectangle cell = {{x, gListRect.coord.y + (r * ROW_H)}, {columnW - 4.0, ROW_H - 2.0}};

            if (k >= gShownCount) {
                continue;
            }
            uint32_t   i    = gShown[k];

            he_fill(cell, he_ink(((int)i == gChosen) ? eInkGrid : eInkField));

            if (whole_list()) {
                snprintf(text, sizeof(text), "%u", (unsigned)(r + 1));
                he_text(cell.coord.x + 3.0, cell.coord.y + 4.0, TEXT_H - 2.0, he_ink(eInkDim), text);
            }
            he_text_fitted(cell.coord.x + (whole_list() ? 18.0 : 4.0), cell.coord.y + 3.0, TEXT_H, columnW - (whole_list() ? 26.0 : 12.0),
                           he_ink(is_playing(i) ? eInkMarked : eInkText), list(i)->name);

            if ((int)i == gChosen) {
                he_outline(cell, he_ink(eInkHeading), 1.0);
            }
            tag_words(list(i)->tags, text, sizeof(text));
            help_tip(cell, list(i)->name, (text[0] != '\0') ? text : NULL);
        }
    }

    if (gShownCount == 0) {
        const char * why = !haken_midi_device().connected ? "No instrument is connected."
                           : (haken_midi_listing() ? "Reading the names..." : (((gFactoryShown ? gFactoryCount : gUserCount) > 0) ? "No name matches." : "No names read yet."));

        he_text(area.coord.x + 4.0, gListRect.coord.y + 4.0, TEXT_H, he_ink(eInkDim), why);
    }
}

static void draw_in_rows(const char * rest, double x, double y, double w, int most) {   // broken at spaces
    for (int row = 0; (row < most) && (*rest != '\0'); row++) {
        char   line[96];
        size_t n = strlen(rest);

        n     = (n < sizeof(line)) ? n : (sizeof(line) - 1);

        while (n > 0) {
            snprintf(line, sizeof(line), "%.*s", (int)n, rest);

            if (((rest[n] == '\0') || (rest[n] == ' ')) && (get_text_width(line, TEXT_H, eNoCache) <= w)) {
                break;
            }
            n--;
        }

        if (n == 0) {
            return;
        }
        he_text(x, y + (row * 14.0), TEXT_H, he_ink(eInkText), line);
        rest += n;
        rest += (*rest == ' ') ? 1 : 0;
    }
}

static void draw_presets(tRectangle area) {
    static const char *const kMacro[] = {"i", "ii", "iii", "iv", "v", "vi"};
    double                   x = area.coord.x, y = area.coord.y;
    double                   sideX = area.coord.x + LIST_W + SIDE_GAP, sideW = area.size.w - LIST_W - SIDE_GAP;
    char                     tags[64], text[160];
    bool                     can      = he_have_view();
    uint32_t                 columns  = (gShownCount + BANK - 1) / BANK;

    he_draw_undo(area);
    x               = he_button(x, y, 44.0, "USER", !gFactoryShown, act_user);
    x               = he_button(x, y, 56.0, "FACTORY", gFactoryShown, act_factory);
    gCategoryMenuAt = (tCoord){
        x, y + 18.0
    };
    x               = he_button(x + 6.0, y, 96.0, (gCategory != NULL) ? gCategory->name : "All kinds", gCategory != NULL, act_category);
    draw_field(FIELD_SEARCH, x + 6.0, y - 0.5, 180.0, "Search", 38.0);
    x              += 200.0;
    x               = he_button(x, y, 24.0, "<", false, (gFirstColumn > 0) ? act_back : NULL);
    x               = he_button(x, y, 24.0, ">", false, ((gFirstColumn + COLUMNS) < columns) ? act_on : NULL);
    (void)he_button(x + 6.0, y, 66.0, haken_midi_listing() ? "READING" : "READ AGAIN", haken_midi_listing(), haken_midi_listing() ? NULL : act_again);
    draw_list(area);

    y               = area.coord.y;
    he_text(sideX, y, TEXT_H, he_ink(eInkHeading), "THIS SOUND");
    draw_field(FIELD_NAME, sideX, y + 18.0, sideW, "Name", 46.0);
    draw_field(FIELD_AUTHOR, sideX, y + 38.0, sideW, "Author", 46.0);
    he_text(sideX, y + 68.0, TEXT_H, he_ink(eInkHeading), "KNOB NAMES");

    for (int i = 0; i < 6; i++) {
        draw_field(FIELD_MACRO + i, sideX + ((i % 2) * ((sideW / 2.0) + 3.0)), y + 86.0 + ((i / 2) * 20.0), (sideW / 2.0) - 3.0, kMacro[i], 18.0);
    }

    he_text(sideX, y + 156.0, TEXT_H, he_ink(eInkHeading), "CATEGORIES");
    x               = sideX;
    gTagMenuAt      = (tCoord){
        sideX, y + 192.0
    };

    for (uint32_t g = 0; g < COUNT(kGroups); g++) {
        x = he_button(x, y + 174.0, 62.0, kGroups[g].title, false, can ? kTagActs[g] : NULL);
    }

    haken_text_field(he_view()->conText, "C=", tags, sizeof(tags));
    tag_words(tags, text, sizeof(text));

    draw_in_rows(text, sideX, y + 196.0, sideW, 4);
    he_text(sideX, y + 264.0, TEXT_H, he_ink(eInkHeading), "CHOSEN PRESET");

    if (gChosen >= 0) {
        if (gFactoryShown) {
            snprintf(text, sizeof(text), "%s", list((uint32_t)gChosen)->name);
        } else {
            snprintf(text, sizeof(text), "%d - %d   %s", (gChosen / BANK) + 1, (gChosen % BANK) + 1, list((uint32_t)gChosen)->name);
        }
        he_text_fitted(sideX, y + 282.0, TEXT_H + 1.0, sideW, he_ink(eInkText), text);
    } else {
        he_text(sideX, y + 282.0, TEXT_H, he_ink(eInkDim), "Click one in the list.");
    }
    x = he_button(sideX, y + 302.0, 56.0, "LOAD", false, ((gChosen >= 0) && haken_midi_device().connected) ? act_load : NULL);
    (void)he_button(x + 10.0, y + 302.0, 84.0, "STORE HERE...", false,
                    (can && !gFactoryShown && (gChosen >= 0) && haken_midi_device().connected) ? act_store : NULL);
}

// ---------------------------------------------------------------------------------------------------------------
// The mouse and keys

static bool press(tCoord at) {
    for (int f = 0; f < FIELDS; f++) {
        if (within_rectangle(at, gFieldRect[f])) {
            if (gTyping != f) {
                start_typing(f);
            } else {
                gField.all = !gField.all;
            }
            return true;
        }
    }

    finish_typing(true);

    if (he_button_press(at)) {
        return true;
    }

    if (within_rectangle(at, gListRect)) {
        uint32_t c = (uint32_t)((at.x - gListRect.coord.x) / (LIST_W / COLUMNS)), r = (uint32_t)((at.y - gListRect.coord.y) / ROW_H);
        uint32_t k = ((gFirstColumn + c) * BANK) + r;

        if (k < gShownCount) {
            bool again = (gChosen == gShown[k]) && ((glfwGetTime() - gLastClickAt) < DOUBLE_CLICK_S);

            gChosen      = gShown[k];
            gLastClickAt = again ? 0.0 : glfwGetTime();

            if (again) {
                act_load();
            }
        }
        return true;
    }
    return false;
}

static void release(tCoord at) {
    (void)he_button_release(at);
}

bool haken_presets_key(int key, int mods) {
    if (gTyping < 0) {
        return false;
    }

    if ((key == GLFW_KEY_TAB) && (gTyping >= FIELD_NAME)) {      // name, author, then the knobs
        static const uint8_t kNext[FIELDS] = {0, FIELD_AUTHOR, 3, 4, 5, 6, 7, FIELD_NAME, FIELD_MACRO};

        start_typing(kNext[gTyping]);
        return true;
    }

    switch (text_field_key(&gField, key, mods)) {
        case eTextDone:
            finish_typing(true);
            break;

        case eTextGivenUp:
            finish_typing(false);
            break;

        default:

            if (gTyping == FIELD_SEARCH) {
                filter();
            }
            break;
    }
    return true;
}

bool haken_presets_char(unsigned int codepoint) {
    if (gTyping < 0) {
        return false;
    }
    (void)text_field_char(&gField, codepoint);

    if (gTyping == FIELD_SEARCH) {
        gFirstColumn = 0;
        filter();
    }
    return true;                          // all of it, or a letter would work something else
}

bool haken_presets_scroll(double rows) {
    static double left;

    if ((panel_mode() != 0) || (panel_page() != PAGE_PRESETS)) {
        return false;
    }
    left -= rows;

    if (fabs(left) >= 1.0) {
        page((left > 0.0) ? 1 : -1);
        left = 0.0;
    }
    return true;
}

void haken_presets_init(tPanelPage * p) {
    *p = (tPanelPage){
        "PRESETS", NULL, 0, draw_presets, press, NULL, release, NULL
    };
}
