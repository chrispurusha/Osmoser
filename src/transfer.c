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
// Notes: Docs/code-notes/transfer.c.md - "// notes §k" refers there.

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#define GL_SILENCE_DEPRECATION    1
#include <GLFW/glfw3.h>
#pragma clang diagnostic pop

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "transfer.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "synthlibPopups.h"
#include "geometry.h"
#include "utilsGraphics.h"

#define BOX_W           (460.0)
#define BOX_H           (104.0)
#define TITLE_H         (24.0)
#define PAD             (14.0)
#define BAR_H           (14.0)
#define SHOW_AFTER_S    (0.3)   // notes §2
#define DONE_HOLD_S     (1.5)

typedef enum {
    eTransferNone = 0,
    eTransferRunning,
    eTransferDone,
    eTransferFailed
} tTransferState;

static tTransferState gState;
static char           gTitle[96];
static char           gText[160];
static double         gFraction = -1.0;
static double         gBeganAt;
static double         gEndedAt;
static bool           gShown;    // drawn at least once: a done that was shown stays its moment

static tRectangle box_rect(void) {
    double w = get_render_width() / gGlobalGuiScale;
    double h = get_render_height() / gGlobalGuiScale;

    return (tRectangle){{
                            (w - BOX_W) / 2.0, (h - BOX_H) / 2.0
                        }, {
                            BOX_W, BOX_H
                        }
    };
}

static bool popup_active(void) {
    double now = glfwGetTime();

    switch (gState) {
        case eTransferRunning: return (now - gBeganAt) >= SHOW_AFTER_S;

        case eTransferDone:    return gShown && ((now - gEndedAt) < DONE_HOLD_S);

        case eTransferFailed:  return true;

        default:               return false;
    }
}

static void popup_render(void) {
    tRectangle box      = box_rect();
    double     x        = box.coord.x + PAD;
    double     y        = box.coord.y + TITLE_H + PAD;
    double     barW     = box.size.w - (2.0 * PAD);

    if (!popup_active()) {   // notes §4: the registry draws every pop-up, open or not
        return;
    }
    gShown   = true;
    draw_panel_chrome(mainArea, box, TITLE_H, gTitle);

    set_rgb_colour((gState == eTransferFailed) ? (tRgb){0.75, 0.10, 0.05}
                                                                          : (tRgb)RGB_BLACK);
    render_text(mainArea, (tRectangle){{x, y}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, gText);
    y       += STANDARD_TEXT_HEIGHT + 12.0;

    if (gState == eTransferFailed) {
        set_rgb_colour((tRgb)RGB_GREY_3);
        render_text(mainArea, (tRectangle){{x, y}, {BLANK_SIZE, STANDARD_TEXT_HEIGHT}}, "Click to close.");
        return;
    }
    double     fraction = (gState == eTransferDone) ? 1.0 : gFraction;

    if (fraction < 0.0) {
        return;
    }
    fraction = (fraction > 1.0) ? 1.0 : fraction;
    set_rgb_colour((tRgb)RGB_GREY_3);
    render_rectangle(mainArea, (tRectangle){{x, y}, {barW, BAR_H}});
    set_rgb_colour((tRgb)RGB_GREEN_ON);
    render_rectangle(mainArea, (tRectangle){{x + 1.0, y + 1.0}, {(barW - 2.0) * fraction, BAR_H - 2.0}});
}

static void dismiss_if_finished(void) {
    if ((gState == eTransferFailed) || (gState == eTransferDone)) {
        gState = eTransferNone;
        synthlib_request_redraw();
    }
}

// notes §3: not modal - clicks on the box are its own, the panel behind keeps working
static bool popup_mouse(tCoord coord, tMouseButton button) {
    tRectangle b      = box_rect();
    bool       inside = (coord.x >= b.coord.x) && (coord.x <= (b.coord.x + b.size.w)) && (coord.y >= b.coord.y) && (coord.y <= (b.coord.y + b.size.h));

    if (inside && (button == mouseButtonLeftDown)) {   // notes §3: a release reaches pop-ups only while a menu is open
        dismiss_if_finished();
    }
    return inside;
}

static bool popup_key(int key, int mods, int action) {
    (void)mods;

    if ((key == GLFW_KEY_ESCAPE) && (action == GLFW_PRESS) && (gState != eTransferRunning)) {
        dismiss_if_finished();
        return true;
    }
    return false;
}

static void popup_tick(void) {
    if ((gState == eTransferRunning) && !gShown && popup_active()) {
        synthlib_request_redraw();
    }

    if ((gState == eTransferDone) && ((glfwGetTime() - gEndedAt) >= DONE_HOLD_S)) {
        gState = eTransferNone;
        synthlib_request_redraw();
    }
}

static const tSynthLibPopup kPopups[] = {
    {
        .name   = "transfer",
        .layer  = SYNTHLIB_POPUP_LAYER_CONTEXT_MENU - 50,    // notes §3: under the menus and alerts
        .modal  = false,
        .active = popup_active,
        .render = popup_render,
        .tick   = popup_tick,
        .mouse  = popup_mouse,
        .key    = popup_key,
    },
};

void transfer_init(void) {
    synthlib_popups_register(kPopups, sizeof(kPopups) / sizeof(kPopups[0]));
}

void transfer_begin(const char * title) {
    snprintf(gTitle, sizeof(gTitle), "%s", title);
    gText[0]  = '\0';
    gFraction = -1.0;
    gState    = eTransferRunning;
    gBeganAt  = glfwGetTime();
    gShown    = false;
    synthlib_request_redraw();
}

void transfer_stage(const char * text, double fraction) {
    if (gState != eTransferRunning) {
        return;
    }

    if ((strcmp(text, gText) != 0) || (fraction != gFraction)) {
        // notes §5: OSMOSER_TIMING=1 logs each stage as it starts - the text up to its first ':' or '('
        size_t was = strcspn(gText, ":("), is = strcspn(text, ":(");

        if ((getenv("OSMOSER_TIMING") != NULL) && ((was != is) || (strncmp(gText, text, is) != 0))) {
            fprintf(stderr, "Osmoser: %7.2f s  %s\n", glfwGetTime() - gBeganAt, text);
        }
        snprintf(gText, sizeof(gText), "%s", text);
        gFraction = fraction;
        synthlib_request_redraw();
    }
}

void transfer_done(const char * text) {
    gShown   = gShown || popup_active();   // a transfer too quick to have been shown closes unseen
    snprintf(gText, sizeof(gText), "%s", text);
    gState   = eTransferDone;
    gEndedAt = glfwGetTime();
    fprintf(stderr, "Osmoser: %s: %s\n", gTitle, text);
    synthlib_request_redraw();
}

void transfer_failed(const char * text) {
    snprintf(gText, sizeof(gText), "%s", text);
    gState   = eTransferFailed;
    gEndedAt = glfwGetTime();
    fprintf(stderr, "Osmoser: %s FAILED: %s\n", gTitle, text);
    synthlib_request_redraw();
}

bool transfer_running(void) {
    return gState == eTransferRunning;
}
