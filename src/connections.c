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

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "connections.h"
#include "buttonPress.h"
#include "geometry.h"
#include "inputState.h"
#include "osmoserHelp.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "utilsGraphics.h"

#define LIST_W        (212.0)
#define GAP           (16.0)
#define TEXT_H        (10.0)
#define SMALL_H       (8.5)
#define LINE_H        (16.0)
#define CHIP_H        (12.0)
#define SOURCE_W      (170.0)
#define AMOUNT_W      (96.0)
#define EDIT_W        (34.0)
#define MUTE_W        (44.0)
#define REMOVE_W      (50.0)
#define DRAG_PX       (3.0)          // a step of a number per this many pixels
#define CLICK_PX      (3.0)          // less than this is a click
#define LINES_MAX     (160)
#define HITS_MAX      (400)
#define MENU_MAX      (130)
#define LABEL_MAX     (80)
#define MENU_CHARS    (42)           // of a formula in the list of amounts

static const tRgb       kText    = {0.92, 0.92, 0.94};
static const tRgb       kDim     = {0.55, 0.55, 0.58};
static const tRgb       kHeading = {0.80, 0.75, 0.45};
static const tRgb       kFormula = {0.95, 0.55, 0.45};
static const tRgb       kFace    = {0.62, 0.62, 0.64};
static const tRgb       kTile    = {0.24, 0.24, 0.26};
static const tRgb       kTileOn  = {0.45, 0.20, 0.17};

static tConnectionsHost gHost;
static int              gBlock   = 0;
static int              gFirst;                       // the first line shown, when they do not all fit

// What can be pressed, as last drawn
typedef enum {
    eHitBlock,
    eHitType,
    eHitSource,      // a connection's other end: its source
    eHitDestination,
    eHitAmount,
    eHitEdit,
    eHitMute,
    eHitRemove,
    eHitAddInput,    // column: which
    eHitAddOutput,   // row: which
    eHitBack,
    eHitMore
} tHitKind;

typedef struct {
    tHitKind   kind;
    int        row, column;
    tRectangle at;
} tHit;

static tHit   gHits[HITS_MAX];
static int    gHitCount;
static tHit   gDown;                                  // the one pressed
static bool   gIsDown;
static tCoord gDownAt;
static bool   gDragged;
static int    gDragFrom;                              // where a number was, on number_at()'s scale

// ---- Drawing ----------------------------------------------------------------------------------------------------------------

static void text_at(double x, double y, double h, tRgb colour, const char * s) {
    set_rgb_colour(colour);
    render_text(mainArea, (tRectangle){{x, y}, {0.0, h}}, s);
}

static double fitted(const char * s, double h, double width) {
    while ((h > 5.5) && (get_text_width(s, h, eNoCache) > width)) {
        h -= 0.5;
    }
    return h;
}

// at the height given if it can be, smaller if it must, and cut short with dots if that is not enough
static void text_in(double x, double y, double w, double h, tRgb colour, const char * s) {
    char   text[MW_TEXT + 4];
    double fh = fitted(s, h, w);
    size_t n;

    snprintf(text, sizeof(text), "%s", s);
    n = strlen(text);

    while ((n > 4) && (get_text_width(text, fh, eNoCache) > w)) {
        n--;
        snprintf(text + n, sizeof(text) - n, "...");
    }
    text_at(x, y + ((h - fh) / 2.0), fh, colour, text);
}

static bool same_hit(const tHit * a, tHitKind kind, int row, int column) {
    return (a->kind == kind) && (a->row == row) && (a->column == column);
}

static void can_press(tHitKind kind, int row, int column, tRectangle at) {
    if (gHitCount < HITS_MAX) {
        gHits[gHitCount++] = (tHit){
            kind, row, column, at
        };
    }
}

static const char * button_help(tHitKind kind, const char * text) {
    switch (kind) {
        case eHitSource:      return "Where this connection comes from.";

        case eHitDestination: return "Where this connection goes.";

        case eHitAmount:      return "How much gets through: a number, something the hand does, or a formula, shown in red. A number is always there; a formula can move.";

        case eHitAddInput:    return "Connects something more to this input.";

        case eHitAddOutput:   return "Sends this somewhere else as well.";

        default:              return help_button(text);
    }
}

static void button(tHitKind kind, int row, int column, double x, double y, double w, const char * text, tRgb face) {
    tRectangle r    = {{x, y}, {w - (2.0 * DRAW_BUTTON_MARGIN), CHIP_H}};
    bool       down = gIsDown && !gDragged && same_hit(&gDown, kind, row, column);
    double     h    = fitted(text, SMALL_H + 0.5, r.size.w - 4.0);

    draw_button(mainArea, r, "", down ? synthlib_button_held_colour(face) : face);
    text_at(x + DRAW_BUTTON_MARGIN + ((r.size.w - get_text_width(text, h, eNoCache)) / 2.0), y + DRAW_BUTTON_MARGIN + ((CHIP_H - h) / 2.0), h, (tRgb)RGB_BLACK, text);
    can_press(kind, row, column, draw_button_bounds(r));
    help_tip(draw_button_bounds(r), text, button_help(kind, text));
}

// ---- The lines ----------------------------------------------------------------------------------------------------------------

typedef enum {
    eLineTitle,
    eLineInput,     // an input's name, with its Add
    eLineOutput,    // a row's name, with its Add
    eLineInto,      // a connection, its source named
    eLineFrom       // a connection, its destination named
} tLineKind;

typedef struct {
    tLineKind    kind;
    int          row, column;
    const char * text;
} tLine;

static tLine gLines[LINES_MAX];
static int   gLineCount;

static void line(tLineKind kind, int row, int column, const char * text) {
    if (gLineCount < LINES_MAX) {
        gLines[gLineCount++] = (tLine){
            kind, row, column, text
        };
    }
}

static uint8_t value_at(const tMatrixSound * s, int row, int column) {
    return s->cell[row][column] & (MW_MUTED - 1);
}

static void make_lines(const tMatrixSound * s) {
    const tMwBlock * b = mw_block(gBlock);

    gLineCount = 0;

    if (b->firstColumn >= 0) {
        line(eLineTitle, 0, 0, "WHAT GOES IN");

        for (int c = b->firstColumn; c <= b->lastColumn; c++) {
            bool any = false;

            for (int r = 0; r < HAKEN_ROWS; r++) {
                any = any || (value_at(s, r, c) != 0);
            }

            if (!any && (mw_input(s, c)->kind == eMwUnused)) {
                continue;
            }
            line(eLineInput, 0, c, NULL);

            for (int r = 0; r < HAKEN_ROWS; r++) {
                if (value_at(s, r, c) != 0) {
                    line(eLineInto, r, c, NULL);
                }
            }
        }
    }

    if (b->firstRow >= 0) {
        line(eLineTitle, 0, 0, "WHERE IT GOES");

        for (int r = b->firstRow; r <= b->lastRow; r++) {
            line(eLineOutput, r, 0, NULL);

            for (int c = 0; c < HAKEN_COLUMNS; c++) {
                if (value_at(s, r, c) != 0) {
                    line(eLineFrom, r, c, NULL);
                }
            }
        }
    }
}

static void draw_connection(const tMatrixSound * s, const tLine * l, double x, double y, double right) {
    uint8_t v     = value_at(s, l->row, l->column);
    bool    muted = (s->cell[l->row][l->column] & MW_MUTED) != 0;
    bool    named = (v >= 1) && (v < HAKEN_FORMULAS);
    double  at    = x + 14.0;
    char    text[MW_TEXT + 32];

    if (l->kind == eLineInto) {
        mw_row_name(s, l->row, text, sizeof(text));
    } else {
        mw_input_name(s, l->column, text, sizeof(text));
    }
    button((l->kind == eLineInto) ? eHitSource : eHitDestination, l->row, l->column, at, y, SOURCE_W, text, kFace);
    at    += SOURCE_W + 4.0;
    text_at(at, y + 5.0, SMALL_H, kDim, ((l->row <= 12) || (l->kind == eLineFrom)) ? "x" : "");
    at    += 9.0;
    mw_amount_words(s, l->row, l->column, text, sizeof(text));
    button(eHitAmount, l->row, l->column, at, y, AMOUNT_W, text, named ? kFormula : kFace);
    at    += AMOUNT_W + 6.0;
    right -= REMOVE_W;
    button(eHitRemove, l->row, l->column, right, y, REMOVE_W, "REMOVE", (tRgb)RGB_GREY_7);
    right -= MUTE_W + 4.0;
    button(eHitMute, l->row, l->column, right, y, MUTE_W, muted ? "MUTED" : "MUTE", muted ? (tRgb)RGB_ORANGE_2 : (tRgb)RGB_GREY_7);

    if (named) {
        int  places = mw_formula_places(s, v);
        char words[MW_TEXT];

        right -= EDIT_W + 4.0;
        button(eHitEdit, l->row, l->column, right, y, EDIT_W, "EDIT", (tRgb)RGB_GREY_7);
        mw_formula_words(s, v, words, sizeof(words));

        if (places > 1) {
            snprintf(text, sizeof(text), "%s   (in %d places)", words, places);
        } else {
            snprintf(text, sizeof(text), "%s", words);
        }
        text_in(at, y + 3.0, right - at - 6.0, TEXT_H, muted ? kDim : kText, text);
    }
}

static void draw_line(const tMatrixSound * s, const tLine * l, double x, double y, double right) {
    char   text[80];
    double w;

    switch (l->kind) {
        case eLineTitle:
            text_at(x, y + 3.0, SMALL_H, kDim, l->text);
            break;

        case eLineInput:
        case eLineOutput:

            if (l->kind == eLineInput) {
                const tMwInput * in = mw_input(s, l->column);

                snprintf(text, sizeof(text), "%s%s%s", in->name, (in->unit[0] != '\0') ? ", " : "", in->unit);
            } else {
                mw_row_name(s, l->row, text, sizeof(text));
            }
            text_at(x + 6.0, y + 3.0, TEXT_H, kHeading, text);
            w = get_text_width(text, TEXT_H, eNoCache);
            help_tip((tRectangle){{x + 6.0, y}, {w, LINE_H}}, text, (l->kind == eLineInput) ? help_input(mw_input(s, l->column)) : help_row(l->row));
            button((l->kind == eLineInput) ? eHitAddInput : eHitAddOutput, l->row, l->column, x + 6.0 + w + 10.0, y, 40.0, "+ ADD", (tRgb)RGB_GREY_7);
            break;

        default:
            draw_connection(s, l, x, y, right);
            break;
    }
}

// ---- The parts, down the left --------------------------------------------------------------------------------------------------

static void goes_to(const tMatrixSound * s, int block, char * out, size_t size) {   // the parts it feeds, in short
    static const char *const kShort[MW_BLOCKS] = {"1", "2", "3", "4", "5", "A", "B", "C", "S1", "S2", "S3", "S4", "S5", "", "", "Out", "Cv1", "Rec", "Cv2", "Dry", ""};
    const tMwBlock *         b                 = mw_block(block);
    size_t                   n                 = 0;

    out[0] = '\0';

    for (int to = 0; (to < MW_BLOCKS) && (b->firstRow >= 0); to++) {
        const tMwBlock * t   = mw_block(to);
        bool             any = false;

        for (int r = b->firstRow; (r <= b->lastRow) && (t->firstColumn >= 0); r++) {
            for (int c = t->firstColumn; c <= t->lastColumn; c++) {
                any = any || (value_at(s, r, c) != 0);
            }
        }

        if (any && (n < size)) {
            n += (size_t)snprintf(out + n, size - n, "%s%s", (n == 0) ? "> " : " ", kShort[to]);
        }
    }
}

static const char * part_help(int block, const char * name) {   // what is in the brackets, else the part itself
    static const char *const kWords[] = {
        "Hiss.",
        "Sound coming into the instrument, or the delay's taps.",
        "What is heard: left and right.",
        "Passes the sound through a short recording of a space or an object.",
        "The instrument's reverb and echo.",
        "Passes the sound through a short recording of a space or an object.",
        "Sound that goes past the effects.",
        "The sum of all the voices, or more of the delay's taps, to be used again.",
    };
    const char *             type     = strchr(name, '(');
    char                     bare[32];

    if (block >= 13) {
        return kWords[block - 13];
    }

    if (type == NULL) {
        return "A shape generator: an envelope or an LFO for the formulas to read.";
    }
    snprintf(bare, sizeof(bare), "%.*s", (int)strcspn(type + 1, ")"), type + 1);
    return help_part(bare);
}

static void draw_parts(const tMatrixSound * s, tRectangle area) {
    double h = area.size.h / MW_BLOCKS;

    h = (h > 20.0) ? 20.0 : h;

    for (int b = 0; b < MW_BLOCKS; b++) {
        tRectangle r    = {{area.coord.x, area.coord.y + (b * h)}, {LIST_W, h - 2.0}};
        bool       used = mw_block_used(s, b);
        char       text[64];
        double     w;

        set_rgb_colour((b == gBlock) ? kTileOn : kTile);
        render_rectangle(mainArea, r);
        goes_to(s, b, text, sizeof(text));
        w = get_text_width(text, SMALL_H, eNoCache);
        w = (w > 74.0) ? 74.0 : w;
        text_in(r.coord.x + LIST_W - w - 5.0, r.coord.y + ((r.size.h - SMALL_H) / 2.0), w + 0.5, SMALL_H, kHeading, text);
        mw_block_name(s, b, text, sizeof(text));
        text_in(r.coord.x + 5.0, r.coord.y + ((r.size.h - TEXT_H) / 2.0), LIST_W - w - 16.0, TEXT_H, used ? kText : kDim, text);
        can_press(eHitBlock, b, 0, r);
        help_tip(r, text, part_help(b, text));
    }
}

void connections_draw(tRectangle area) {
    const tMatrixSound * s = gHost.sound();
    double               x = area.coord.x + LIST_W + GAP, right = area.coord.x + area.size.w;
    double               y = area.coord.y;
    int                  room;
    char                 text[80];

    gHitCount = 0;

    if (s == NULL) {
        return;
    }
    draw_parts(s, area);
    make_lines(s);

    mw_block_name(s, gBlock, text, sizeof(text));
    text_at(x, y, 15.0, kText, text);

    if ((gBlock < 13) || (gBlock == 14) || (gBlock == 20)) {   // the ones that can be something else
        button(eHitType, gBlock, 0, x + get_text_width(text, 15.0, eNoCache) + 14.0, y, 80.0, "CHANGE...", (tRgb)RGB_GREY_7);
    }
    y        += 22.0;
    room      = (int)((area.coord.y + area.size.h - 14.0 - y) / LINE_H);

    if (gFirst > (gLineCount - room)) {
        gFirst = gLineCount - room;
    }
    gFirst    = (gFirst < 0) ? 0 : gFirst;

    if (gFirst > 0) {
        button(eHitBack, 0, 0, right - 116.0, area.coord.y, 56.0, "BACK", (tRgb)RGB_GREY_7);
    }

    if ((gFirst + room) < gLineCount) {
        button(eHitMore, room, 0, right - 56.0, area.coord.y, 56.0, "MORE", (tRgb)RGB_GREY_7);
    }

    for (int i = gFirst; (i < gLineCount) && (i < (gFirst + room)); i++) {
        draw_line(s, &gLines[i], x, y + ((i - gFirst) * LINE_H), right);
    }

    text_in(x, area.coord.y + area.size.h - SMALL_H - 1.0, right - x, SMALL_H, kDim,
            "Click a name or an amount to choose another; drag a number up or down. An amount in red is a formula, and changing it changes every place it is in.");
}

// ---- Choosing -----------------------------------------------------------------------------------------------------------------

static char         gNames[MENU_MAX][LABEL_MAX];
static const char * gNameList[MENU_MAX];
static int          gMeans[MENU_MAX];      // what each entry stands for
static int          gMenuCount;
static int          gMenuRow, gMenuColumn; // the connection the list is about
static bool         gMenuNew;              // it is not made yet

static void menu_clear(void) {
    gMenuCount = 0;
}

static void menu_add(int means, const char * text) {
    if (gMenuCount < MENU_MAX) {
        snprintf(gNames[gMenuCount], LABEL_MAX, "%s", text);
        gNameList[gMenuCount] = gNames[gMenuCount];
        gMeans[gMenuCount++]  = means;
    }
}

static void connect(int row, int column) {   // a new one, with an amount that will be heard
    const tMatrixSound * s      = gHost.sound();
    uint16_t             digits = 0;
    uint8_t              value  = mw_first_value(s, row, column, &digits);

    gHost.apply(&(tMwEdit){eMwCell, (uint8_t)row, (uint8_t)column, value, digits, NULL}, 1, "Add Connection");
}

static void move_to(int row, int column) {
    const tMatrixSound * s    = gHost.sound();
    const tMwEdit        e[2] = {
        {eMwCell, (uint8_t)gMenuRow, (uint8_t)gMenuColumn,                              0,                                0, NULL},
        {eMwCell, (uint8_t)row,      (uint8_t)column,      s->cell[gMenuRow][gMenuColumn], s->digits[gMenuRow][gMenuColumn], NULL},
    };

    gHost.apply(e, 2, "Move Connection");
}

static void pick_end(int index) {   // of a connection: its source or its destination, row x 100 + column
    int row    = gMeans[index] / 100;
    int column = gMeans[index] % 100;

    if (gMenuNew) {
        connect(row, column);
    } else if ((row != gMenuRow) || (column != gMenuColumn)) {
        move_to(row, column);
    }
}

static void choose_source(int row, int column, bool make, tRectangle under) {
    static const uint8_t kOrder[] = {13, 14, 15, 16, 1, 2, 3, 4, 5, 6, 7, 8, 0, 9, 10, 11, 12};
    const tMatrixSound * s        = gHost.sound();
    bool                 plus     = false;
    char                 text[64];

    menu_clear();

    for (size_t i = 0; i < sizeof(kOrder); i++) {
        int r = kOrder[i];

        if (value_at(s, r, column) != 0) {   // taken: one of each
            continue;
        }

        if ((r == 13) || (r == 14)) {        // two rows that do the same
            if (plus || (!make && ((row == 13) || (row == 14)))) {
                continue;
            }
            plus = true;
        }
        mw_row_name(s, r, text, sizeof(text));

        if (r >= 13) {
            snprintf(text, sizeof(text), "%s", (r <= 14) ? "Plus a value" : ((r == 15) ? "Minus a value" : "All of it times a value"));
        }
        menu_add((r * 100) + column, text);
    }

    gMenuRow    = row;
    gMenuColumn = column;
    gMenuNew    = make;
    gHost.menu(under, gNameList, gMenuCount, pick_end);
}

static void choose_destination(int row, int column, bool make, tRectangle under) {
    const tMatrixSound * s = gHost.sound();
    char                 text[80];

    menu_clear();

    for (int pass = 0; pass < 2; pass++) {   // the inputs that take a sound first
        for (int c = 0; c < HAKEN_COLUMNS; c++) {
            tMwKind kind  = mw_input(s, c)->kind;
            bool    sound = (kind == eMwSound) || (kind == eMwOut);

            if ((kind == eMwUnused) || (value_at(s, row, c) != 0) || (sound != (pass == 0))) {
                continue;
            }
            mw_input_name(s, c, text, sizeof(text));
            menu_add((row * 100) + c, text);
        }
    }

    gMenuRow    = row;
    gMenuColumn = column;
    gMenuNew    = make;
    gHost.menu(under, gNameList, gMenuCount, pick_end);
}

enum {
    kMeansRecipe = 1000,
    kMeansCopy   = 2000
};

static void pick_amount(int index) {
    const tMatrixSound * s     = gHost.sound();
    uint8_t              muted = s->cell[gMenuRow][gMenuColumn] & MW_MUTED;
    int                  means = gMeans[index], n = 0, formula = 0;
    tMwEdit              e[MW_EDITS];

    if (means >= kMeansCopy) {
        formula = mw_free_formula(s);
        e[n++]  = (tMwEdit){
            eMwFormula, (uint8_t)formula, 0, 0, 0, s->formula[means - kMeansCopy]
        };
    } else if (means >= kMeansRecipe) {
        n = mw_recipe(s, means - kMeansRecipe, e, &formula);
    }

    if ((means >= kMeansRecipe) && (formula == 0)) {
        return;
    }
    e[n++] = (tMwEdit){
        eMwCell, (uint8_t)gMenuRow, (uint8_t)gMenuColumn, (uint8_t)(((formula != 0) ? formula : means) | muted), (means == MW_DECIMAL) ? 5000 : 0, NULL
    };
    gHost.apply(e, n, "Change Amount");
}

static void choose_amount(int row, int column, tRectangle under) {   // notes §3
    const tMatrixSound * s   = gHost.sound();
    uint8_t              now = value_at(s, row, column);
    char                 text[LABEL_MAX], name[8], words[MW_TEXT];

    menu_clear();
    menu_add(45, "Gate: 1 while the key is down");
    menu_add(46, "Key pitch");
    menu_add(47, "Y");
    menu_add(48, "Z pressure");
    menu_add(MW_DECIMAL, "A number under 1, to drag");
    menu_add(50, "A number from 1 to 9, to drag");

    if (row <= 12) {
        menu_add(59, "Itself, squared");
        menu_add(60, "Itself, cubed");
    }

    if ((now >= 1) && (now < HAKEN_FORMULAS) && (mw_formula_places(s, now) > 1) && (mw_free_formula(s) != 0) && s->known[now]) {
        mw_formula_name(now, name, sizeof(name));
        snprintf(text, sizeof(text), "New: a copy of %s, for here alone", name);
        menu_add(kMeansCopy + now, text);
    }

    for (int i = 0; i < mw_recipes(); i++) {
        const char * recipe = mw_recipe_name(s, i);

        if (recipe != NULL) {
            menu_add(kMeansRecipe + i, recipe);
        }
    }

    for (int f = 1; f < HAKEN_FORMULAS; f++) {
        if (mw_formula_places(s, f) == 0) {
            continue;
        }
        mw_formula_name(f, name, sizeof(name));
        mw_formula_words(s, f, words, sizeof(words));
        snprintf(text, sizeof(text), "%s:  %s", name, words);

        if (strlen(text) > MENU_CHARS) {
            snprintf(text + MENU_CHARS - 3, 4, "...");
        }
        menu_add(f, text);
    }

    gMenuRow    = row;
    gMenuColumn = column;
    gHost.menu(under, gNameList, gMenuCount, pick_amount);
}

// ---- The mouse ------------------------------------------------------------------------------------------------------------------

// notes §4: .01 to .99 in hundredths, then 1 to 9
static int number_at(const tMatrixSound * s, int row, int column) {   // -1: not a number
    uint8_t v = value_at(s, row, column);

    if (v == MW_DECIMAL) {
        return (s->digits[row][column] + 50) / 100;
    }
    return ((v >= 50) && (v <= 58)) ? (100 + ((v - 50) * 10)) : -1;
}

static void set_number(int row, int column, int to) {
    const tMatrixSound * s     = gHost.sound();
    uint8_t              muted = s->cell[row][column] & MW_MUTED;
    uint8_t              value;
    uint16_t             digits;

    to     = (to < 1) ? 1 : ((to > 180) ? 180 : to);
    value  = (to < 100) ? MW_DECIMAL : (uint8_t)(50 + ((to - 100) / 10));
    digits = (to < 100) ? (uint16_t)(to * 100) : 0;

    if ((value != value_at(s, row, column)) || (digits != s->digits[row][column])) {
        gHost.apply(&(tMwEdit){eMwCell, (uint8_t)row, (uint8_t)column, (uint8_t)(value | muted), digits, NULL}, 1, "Change Amount");
    }
}

void connections_init(const tConnectionsHost * host) {
    gHost = *host;
}

void connections_show(int block) {
    if ((block >= 0) && (block < MW_BLOCKS)) {
        gFirst = (block != gBlock) ? 0 : gFirst;
        gBlock = block;
    }
}

bool connections_press(tCoord at) {
    gIsDown = false;

    for (int i = 0; i < gHitCount; i++) {
        if (within_rectangle(at, gHits[i].at)) {
            gDown     = gHits[i];
            gIsDown   = true;
            gDownAt   = at;
            gDragged  = false;
            gDragFrom = (gDown.kind == eHitAmount) ? number_at(gHost.sound(), gDown.row, gDown.column) : -1;
            return true;
        }
    }

    return false;
}

void connections_drag(tCoord at) {
    if (!gIsDown || (gDragFrom < 0)) {
        return;
    }
    double up = gDownAt.y - at.y;

    if (!gDragged && (fabs(up) < CLICK_PX)) {
        return;
    }
    gDragged = true;
    set_number(gDown.row, gDown.column, gDragFrom + (int)lround(up / (shift_modifier_held() ? (DRAG_PX * 3.0) : DRAG_PX)));
}

void connections_release(tCoord at) {
    bool                 acts = gIsDown && !gDragged && within_rectangle(at, gDown.at);
    const tHit           h    = gDown;

    gIsDown  = false;
    gDragged = false;

    if (!acts) {
        return;
    }
    const tMatrixSound * s    = gHost.sound();

    switch (h.kind) {
        case eHitBlock:     connections_show(h.row);
            break;

        case eHitType:      gHost.chooseType(h.row, h.at);
            break;

        case eHitSource:      choose_source(h.row, h.column, false, h.at);
            break;

        case eHitDestination: choose_destination(h.row, h.column, false, h.at);
            break;

        case eHitAmount:    choose_amount(h.row, h.column, h.at);
            break;

        case eHitEdit:      gHost.openFormula(value_at(s, h.row, h.column));
            break;

        case eHitMute:
            gHost.apply(&(tMwEdit){eMwCell, (uint8_t)h.row, (uint8_t)h.column, s->cell[h.row][h.column] ^ MW_MUTED, s->digits[h.row][h.column], NULL}, 1,
                        (s->cell[h.row][h.column] & MW_MUTED) ? "Unmute Connection" : "Mute Connection");
            break;

        case eHitRemove:
            gHost.apply(&(tMwEdit){eMwCell, (uint8_t)h.row, (uint8_t)h.column, 0, 0, NULL}, 1, "Remove Connection");
            break;

        case eHitAddInput:  choose_source(-1, h.column, true, h.at);
            break;

        case eHitAddOutput: choose_destination(h.row, -1, true, h.at);
            break;

        case eHitBack:      gFirst -= 12;
            break;

        default:            gFirst += 12;
            break;
    }
}
