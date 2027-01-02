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

// Notes: Docs/code-notes/hakenGraphs.c.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hakenGraphs.h"
#include "hakenShared.h"
#include "osmoserHelp.h"
#include "tooltip.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "geometry.h"
#include "utilsGraphics.h"
#include "inputState.h"

#define GRAPHS       (3)
#define TOP_VALUE    (96)
#define MIDDLE       (48)
#define BUTTONS_W    (76.0)
#define GAP          (14.0)
#define TITLE_H      (14.0)

static const char *const kTitle[GRAPHS] = {"MAIN GRAPH", "OFFSET 1", "OFFSET 2"};

static tRectangle        gRect[GRAPHS];
static int               gHeld          = -1; // the graph being drawn on
static int               gLastPoint;
static int               gLastValue;
static uint8_t           gCopied[HAKEN_GRAPH_POINTS];
static bool              gHaveCopy;

static int graph_get(int g, int point) {
    return he_get((tHakenStore)(eStoreGraph + g), (uint8_t)point);
}

static void graph_put(int g, const uint8_t * values) {
    tHakenPoke pokes[HAKEN_GRAPH_POINTS];

    for (uint8_t i = 0; i < HAKEN_GRAPH_POINTS; i++) {
        pokes[i] = (tHakenPoke){
            i, values[i]
        };
    }

    he_set_many((tHakenStore)(eStoreGraph + g), pokes, HAKEN_GRAPH_POINTS);
}

static void flat(int g) {
    uint8_t values[HAKEN_GRAPH_POINTS];

    memset(values, (g == 0) ? TOP_VALUE : MIDDLE, sizeof(values));
    graph_put(g, values);
}

static void smooth(int g) {                // each point with its neighbours, the ends kept
    uint8_t values[HAKEN_GRAPH_POINTS];

    for (int i = 0; i < HAKEN_GRAPH_POINTS; i++) {
        int before = graph_get(g, (i > 0) ? (i - 1) : i);
        int after  = graph_get(g, (i < (HAKEN_GRAPH_POINTS - 1)) ? (i + 1) : i);

        values[i] = (uint8_t)lround((before + (2.0 * graph_get(g, i)) + after) / 4.0);
    }

    graph_put(g, values);
}

static void copy(int g) {
    for (int i = 0; i < HAKEN_GRAPH_POINTS; i++) {
        gCopied[i] = (uint8_t)graph_get(g, i);
    }

    gHaveCopy = true;
}

#define ACTIONS(n)                  \
   static void flat_ ## n(void) {   \
       flat(n);                     \
   }                                \
   static void smooth_ ## n(void) { \
       smooth(n);                   \
   }                                \
   static void copy_ ## n(void) {   \
       copy(n);                     \
   }                                \
   static void paste_ ## n(void) {  \
       graph_put(n, gCopied);       \
   }

ACTIONS(0)
ACTIONS(1)
ACTIONS(2)

static void(*const kFlat[])(void)   = {flat_0, flat_1, flat_2};
static void(*const kSmooth[])(void) = {smooth_0, smooth_1, smooth_2};
static void(*const kCopy[])(void)   = {copy_0, copy_1, copy_2};
static void(*const kPaste[])(void)  = {paste_0, paste_1, paste_2};

static void value_text(int g, int value, char * out, size_t size) {
    if (g == 0) {
        snprintf(out, size, "%.2f", value / (double)TOP_VALUE);
    } else {
        snprintf(out, size, "%+.2f", (value - MIDDLE) / (double)MIDDLE);
    }
}

static int point_at(tRectangle r, double x) {
    int i = (int)floor(((x - r.coord.x) * HAKEN_GRAPH_POINTS) / r.size.w);

    return (i < 0) ? 0 : ((i >= HAKEN_GRAPH_POINTS) ? (HAKEN_GRAPH_POINTS - 1) : i);
}

static int value_at(tRectangle r, double y) {
    int v = (int)lround(((r.coord.y + r.size.h - y) * TOP_VALUE) / r.size.h);

    return (v < 0) ? 0 : ((v > TOP_VALUE) ? TOP_VALUE : v);
}

static void draw_graph(int g, tRectangle r) {
    double w    = r.size.w / HAKEN_GRAPH_POINTS;
    double zero = (g == 0) ? r.size.h : (r.size.h / 2.0);
    tRgb   bar  = (g == 0) ? he_ink(eInkHeading) : he_ink(eInkValue);
    char   text[16], title[32], value[16];

    he_fill(r, he_ink(eInkField));

    for (int i = 0; i < HAKEN_GRAPH_POINTS; i++) {
        double     x      = r.coord.x + (i * w);
        double     h      = (graph_get(g, i) * r.size.h) / TOP_VALUE;
        double     y      = r.size.h - h;

        if ((i % 8) == 0) {
            snprintf(text, sizeof(text), "%d", i + 1);
            he_text(x + 1.0, r.coord.y + r.size.h + 1.0, 7.0, he_ink(eInkDim), text);
        }
        he_fill((tRectangle){{x + 1.0, r.coord.y + ((y < zero) ? y : zero)}, {w - 2.0, fabs(zero - y) + 1.0}}, bar);

        tRectangle column = {{x, r.coord.y}, {w, r.size.h}};

        if (tooltip_wanted(column)) {
            value_text(g, graph_get(g, i), value, sizeof(value));
            snprintf(title, sizeof(title), "Point %d: %s", i + 1, value);
            help_tip(column, title, help_button(kTitle[g]));
        }
    }

    he_outline(r, he_ink(eInkDim), 1.0);
}

static void draw_graphs(tRectangle area) {
    double h = ((area.size.h - 20.0) / GRAPHS) - GAP - TITLE_H;

    he_draw_undo(area);

    for (int g = 0; g < GRAPHS; g++) {
        double y   = area.coord.y + (g * (h + GAP + TITLE_H));
        double x   = area.coord.x + area.size.w - BUTTONS_W + 8.0;
        bool   can = he_have_view();

        gRect[g] = (tRectangle){{
                                    area.coord.x, y + TITLE_H
                                }, {
                                    area.size.w - BUTTONS_W, h
                                }
        };
        he_text(area.coord.x, y, 10.0, he_ink(eInkHeading), kTitle[g]);
        he_text(area.coord.x + 90.0, y + 1.0, 8.0, he_ink(eInkDim), (g == 0) ? "0 at the foot, full at the top" : "none along the middle, more above it, less below");
        draw_graph(g, gRect[g]);
        (void)he_button(x, y + TITLE_H, 56.0, "FLAT", false, can ? kFlat[g] : NULL);
        (void)he_button(x, y + TITLE_H + 20.0, 56.0, "SMOOTH", false, can ? kSmooth[g] : NULL);
        (void)he_button(x, y + TITLE_H + 40.0, 56.0, "COPY", false, can ? kCopy[g] : NULL);
        (void)he_button(x, y + TITLE_H + 60.0, 56.0, "PASTE", false, (can && gHaveCopy) ? kPaste[g] : NULL);
    }
}

static void draw_to(tCoord at) {          // a line from where the pointer was: a fast drag leaves no gaps
    int        point = point_at(gRect[gHeld], at.x);
    int        value = value_at(gRect[gHeld], at.y);
    int        step  = (point >= gLastPoint) ? 1 : -1;
    int        count = abs(point - gLastPoint);
    tHakenPoke pokes[HAKEN_GRAPH_POINTS];

    for (int k = 0; k <= count; k++) {
        double along = (count > 0) ? ((double)k / count) : 1.0;

        pokes[k] = (tHakenPoke){
            (uint8_t)(gLastPoint + (k * step)), (uint8_t)lround(gLastValue + ((value - gLastValue) * along))
        };
    }

    he_set_many((tHakenStore)(eStoreGraph + gHeld), pokes, (uint32_t)count + 1);
    gLastPoint = point;
    gLastValue = value;
}

static bool press(tCoord at) {
    if (he_button_press(at)) {
        return true;
    }

    for (int g = 0; (g < GRAPHS) && he_have_view(); g++) {
        if (within_rectangle(at, gRect[g])) {
            gHeld      = g;
            gLastPoint = point_at(gRect[g], at.x);
            gLastValue = value_at(gRect[g], at.y);
            draw_to(at);
            return true;
        }
    }

    return false;
}

static void drag(tCoord at) {
    if (gHeld >= 0) {
        draw_to(at);
    }
}

static void release(tCoord at) {
    (void)he_button_release(at);
    gHeld = -1;
}

void haken_graphs_init(tPanelPage * page) {
    *page = (tPanelPage){
        "GRAPHS", NULL, 0, draw_graphs, press, drag, release, NULL
    };
}
