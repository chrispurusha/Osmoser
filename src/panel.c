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
// Notes: Docs/code-notes/panel.c.md - "// notes §k" refers there.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "panel.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "geometry.h"
#include "utilsGraphics.h"
#include "contextMenu.h"
#include "buttonPress.h"
#include "inputState.h"
#include "tooltip.h"

#define MARGIN_X           (16.0)
#define TAB_H              (14.0)
#define TAB_GAP            (6.0)
#define TAB_PAD            (4.0)
#define TAB_ROW            (22.0)   // mode tabs, then page tabs below them
#define TAB_TO_PAGE        (54.0)
#define ROW_H              (112.0)
#define SECTION_GAP        (16.0)
#define CONTROL_W          (58.0)
#define DIAL_SIZE          (40.0)
#define LABEL_H            (11.0)
#define LABEL_MIN_H        (7.0)
#define LABEL_CLEAR        (4.0)
#define HEADING_TO_DIAL    (34.0)
#define BUTTON_H           (12.0)
#define DRAG_PIXELS        (200.0)    // a dial from end to end
#define DRAG_FINE          (0.25)     // with shift held
#define DOUBLE_CLICK_S     (0.4)
#define MAX_PLACED         (64)
#define MAX_PAGES          (12)
#define MAX_MODES          (4)
#define OPENING_SLOP       (4.0)      // notes §4
#define MENU_MAX           (96)
#define MENU_CELL_W        (96.0)
#define MENU_ROWS          (12)
#define ENV_COLUMNS        (3)        // notes §8: an envelope's drawing, in control columns
#define MAX_SECTIONS       (16)

typedef struct {
    const tPanelControl * control;
    const tPanelSection * section;
    tRectangle            dial;
    double                x;
} tPlaced;

static const tPanelMode *    gModes;
static uint32_t              gModeCount;
static uint32_t              gMode;
static uint32_t              gPageOf[MAX_MODES];   // each mode remembers its page
static tRectangle            gModeTabs[MAX_MODES];
static bool                  gUnavailable[MAX_MODES];
static tPanelHost            gHost;
static double                gValue[PANEL_MAX_CONTROLS];
static tRectangle            gTabs[MAX_PAGES];
static tPlaced               gPlaced[MAX_PLACED];
static uint32_t              gPlacedCount;
static const tPanelSection * gEnvSection[MAX_SECTIONS];   // notes §8: the sections with an envelope on this page, and
static tRectangle            gEnvRect[MAX_SECTIONS];      // where each is drawn
static uint32_t              gEnvCount;
static int                   gEnvGrabbed = -1;            // the envelope whose point is held, and the point
static int                   gEnvPoint   = -1;
static tCoord                gEnvGrabAt;
static tCoord                gPointer;       // for the envelopes' hover

static bool                  gPageGrabbed;   // notes §9: a drawn page has the mouse
static const tPanelControl * gGrabbed;
static double                gGrabValue;
static tCoord                gGrabFrom;
static const void *          gLastPressed;
static double                gLastPressAt;
static const tPanelControl * gMenuFor;
static tMenuItem             gMenuItems[MENU_MAX + 1];
static bool                  gOpeningClick;
static tCoord                gOpeningAt;

static const tPanelPage * current_page(void) {
    if ((gModes == NULL) || (gMode >= gModeCount) || (gPageOf[gMode] >= gModes[gMode].count)) {
        return NULL;
    }
    return &gModes[gMode].pages[gPageOf[gMode]];
}

static double now_seconds(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}

void panel_init(const tPanelMode * modes, uint32_t count, const tPanelHost * host) {
    gModes     = modes;
    gModeCount = (count < MAX_MODES) ? count : MAX_MODES;
    gHost      = *host;

    for (uint32_t m = 0; m < gModeCount; m++) {
        for (uint32_t p = 0; p < modes[m].count; p++) {
            const tPanelPage * page = &modes[m].pages[p];

            for (uint32_t s = 0; s < page->count; s++) {
                for (uint32_t c = 0; c < page->sections[s].count; c++) {
                    const tPanelControl * control = &page->sections[s].controls[c];

                    if (control->id < PANEL_MAX_CONTROLS) {
                        gValue[control->id] = control->initial;
                    }
                }
            }
        }
    }
}

// one mode's controls back to their initial values
void panel_reset_mode(uint32_t m) {
    if (m < gModeCount) {
        for (uint32_t p = 0; p < gModes[m].count; p++) {
            const tPanelPage * page = &gModes[m].pages[p];

            for (uint32_t s = 0; s < page->count; s++) {
                for (uint32_t c = 0; c < page->sections[s].count; c++) {
                    const tPanelControl * control = &page->sections[s].controls[c];

                    if (control->id < PANEL_MAX_CONTROLS) {
                        gValue[control->id] = control->initial;
                    }
                }
            }
        }
    }
}

// every control back to its initial value
void panel_reset(void) {
    for (uint32_t m = 0; m < gModeCount; m++) {
        panel_reset_mode(m);
    }
}

double panel_value(uint32_t id) {
    return (id < PANEL_MAX_CONTROLS) ? gValue[id] : 0.0;
}

void panel_set_value(uint32_t id, double normalized) {
    if (id < PANEL_MAX_CONTROLS) {
        gValue[id] = (normalized < 0.0) ? 0.0 : ((normalized > 1.0) ? 1.0 : normalized);
    }
}

void panel_set_available(uint32_t mode, bool available) {
    if (mode < MAX_MODES) {
        gUnavailable[mode] = !available;
    }
}

uint32_t panel_mode(void) {
    return gMode;
}

uint32_t panel_page(void) {
    return (gMode < MAX_MODES) ? gPageOf[gMode] : 0;
}

void panel_show(uint32_t mode, uint32_t page) {
    if ((mode < gModeCount) && (page < gModes[mode].count)) {
        gMode         = mode;
        gPageOf[mode] = page;
        synthlib_request_redraw();
    }
}

bool panel_dragging(void) {
    return (gGrabbed != NULL) || (gEnvGrabbed >= 0) || gPageGrabbed;
}

// notes §8: an envelope point under the pointer is drawn lit
void panel_hover(tCoord at) {
    int                was = -1, now = -1;
    const tPanelPage * page = current_page();

    if ((page != NULL) && (page->hover != NULL)) {
        page->hover(at);
    }

    for (uint32_t e = 0; (e < gEnvCount) && (gHost.envelope != NULL); e++) {
        if ((was < 0) && (synthlib_envelope_hit(gEnvRect[e], gEnvSection[e]->envelope, gHost.envelope, gPointer) >= 0)) {
            was = (int)e;
        }

        if ((now < 0) && (synthlib_envelope_hit(gEnvRect[e], gEnvSection[e]->envelope, gHost.envelope, at) >= 0)) {
            now = (int)e;
        }
    }

    gPointer = at;

    if ((was >= 0) || (now >= 0)) {
        synthlib_request_redraw();
    }
}

static int32_t step_of(const tPanelControl * c) {
    long step = lround(gValue[c->id] * c->steps);

    return (int32_t)((step < 0) ? 0 : ((step > c->steps) ? c->steps : step));
}

static void set_from_user(const tPanelControl * c, double normalized) {
    panel_set_value(c->id, normalized);

    if (gHost.changed != NULL) {
        gHost.changed(c->id, gValue[c->id]);
    }
    synthlib_request_redraw();
}

static const tPanelControl * control_by_id(uint32_t id) {
    for (uint32_t i = 0; i < gPlacedCount; i++) {
        if (gPlaced[i].control->id == id) {
            return gPlaced[i].control;
        }
    }

    return NULL;
}

static bool is_toggle(const tPanelControl * c) {
    return (c->kind == ePanelChoice) && (c->steps == 1);
}

static bool off_name(const char * name) {
    return (strcasecmp(name, "OFF") == 0) || (strcasecmp(name, "REST") == 0) || (strcasecmp(name, "BYPASS") == 0);
}

// notes §1: sections flow left to right and wrap onto a new row when the next would not fit
static void layout(tRectangle area) {
    gPlacedCount = 0;
    gEnvCount    = 0;

    const tPanelPage * page  = current_page();

    if (page == NULL) {
        return;
    }
    double             right = area.coord.x + area.size.w - MARGIN_X;
    double             x     = area.coord.x + MARGIN_X;
    double             y     = area.coord.y + TAB_TO_PAGE;

    for (uint32_t s = 0; s < page->count; s++) {
        const tPanelSection * section = &page->sections[s];
        double                w       = (section->count + ((section->envelope != NULL) ? ENV_COLUMNS : 0)) * CONTROL_W;

        if ((x > (area.coord.x + MARGIN_X)) && ((x + w) > right)) {
            x  = area.coord.x + MARGIN_X;
            y += ROW_H;
        }

        if ((section->envelope != NULL) && (gEnvCount < MAX_SECTIONS)) {   // notes §8: right of its controls
            gEnvSection[gEnvCount] = section;
            gEnvRect[gEnvCount]    = (tRectangle){{
                                                      x + (section->count * CONTROL_W), y + HEADING_TO_DIAL - 14.0
                                                  }, {
                                                      (ENV_COLUMNS * CONTROL_W) - 6.0, DIAL_SIZE + 34.0
                                                  }
            };
            gEnvCount++;
        }

        for (uint32_t i = 0; (i < section->count) && (gPlacedCount < MAX_PLACED); i++) {
            double cx = x + (i * CONTROL_W);

            gPlaced[gPlacedCount++] = (tPlaced){
                &section->controls[i], section, {{
                                                     cx + ((CONTROL_W - DIAL_SIZE) / 2.0), y + HEADING_TO_DIAL
                                                 }, {
                                                     DIAL_SIZE, DIAL_SIZE
                                                 }
                }, cx
            };
        }

        x += w + SECTION_GAP;
    }
}

static tRectangle button_rect(const tPlaced * pc) {
    return (tRectangle){{
                            pc->x, pc->dial.coord.y + ((DIAL_SIZE - BUTTON_H) / 2.0)
                        }, {
                            CONTROL_W - 6.0, BUTTON_H
                        }
    };
}

static tRectangle control_area(const tPlaced * pc) {   // notes §6, with its label
    return (tRectangle){{
                            pc->x, pc->dial.coord.y - 16.0
                        }, {
                            CONTROL_W, DIAL_SIZE + 36.0
                        }
    };
}

static void fitted_text(double x, double y, const char * text) {
    double h = LABEL_H;

    while ((h > LABEL_MIN_H) && (get_text_width(text, h, eNoCache) > (CONTROL_W - LABEL_CLEAR))) {
        h -= 0.5;
    }
    render_text(mainArea, (tRectangle){{x, y + (LABEL_H - h)}, {0.0, h}}, text);
}

static void fitted_button(tRectangle r, const char * text, tRgb colour, tRgb textColour) {
    double h = r.size.h;

    while ((h > LABEL_MIN_H) && (get_text_width(text, h, eNoCache) > r.size.w)) {
        h -= 0.5;
    }
    draw_button(mainArea, r, "", colour);
    set_rgb_colour(textColour);
    render_text(mainArea, (tRectangle){{r.coord.x + DRAW_BUTTON_MARGIN, r.coord.y + DRAW_BUTTON_MARGIN + ((r.size.h - h) / 2.0)}, {0.0, h}}, text);
}

static void value_text(const tPanelControl * c, char * out, size_t size) {
    if ((gHost.text != NULL) && gHost.text(c->id, gValue[c->id], out, size)) {
        return;
    }

    if (c->names != NULL) {
        snprintf(out, size, "%s", c->names[step_of(c)]);
    } else {
        snprintf(out, size, "%d", step_of(c));
    }
}

static void draw_tab_row(tRectangle * rects, uint32_t count, const char * (*title)(uint32_t), uint32_t selected, tRgb on, double x, double y) {
    for (uint32_t i = 0; i < count; i++) {
        double w      = get_text_width(title(i), TAB_H, eNoCache) + (2.0 * TAB_PAD);
        tRgb   colour = (i == selected) ? on : (tRgb)RGB_GREY_7;

        rects[i] = (tRectangle){{
                                    x, y
                                }, {
                                    w, TAB_H
                                }
        };
        draw_button(mainArea, rects[i], "", synthlib_button_held(&rects[i]) ? synthlib_button_held_colour(colour) : colour);
        set_rgb_colour(contrasting_text_colour(colour));
        render_text(mainArea, (tRectangle){{x + DRAW_BUTTON_MARGIN + TAB_PAD, y + DRAW_BUTTON_MARGIN}, {0.0, TAB_H}}, title(i));
        x       += w + TAB_GAP;
    }
}

static const char * mode_title(uint32_t i) {
    return gModes[i].title;
}

static const char * page_title(uint32_t i) {
    return gModes[gMode].pages[i].title;
}

// notes §11: what the thing is, its value, and what it does
static void tip(tRectangle area, const char * group, const char * name, const char * value, const char * help) {
    char text[480];

    if ((help != NULL) && tooltip_wanted(area)) {
        snprintf(text, sizeof(text), "%s%s%s%s%s\n%s", group, (group[0] != '\0') ? " / " : "", name, (value[0] != '\0') ? ": " : "", value, help);
        tooltip_at(area, text);
    }
}

static void tab_tips(void) {
    const char * mode = gModes[gMode].title;

    if (gHost.tabHelp == NULL) {
        return;
    }

    for (uint32_t m = 0; m < gModeCount; m++) {
        tip(draw_button_bounds(gModeTabs[m]), "", gModes[m].title, "", gHost.tabHelp(gModes[m].title, NULL));
    }

    for (uint32_t p = 0; p < gModes[gMode].count; p++) {
        tip(draw_button_bounds(gTabs[p]), mode, gModes[gMode].pages[p].title, "", gHost.tabHelp(mode, gModes[gMode].pages[p].title));
    }
}

// notes §5
static void draw_tabs(tRectangle area) {
    double x = area.coord.x + MARGIN_X;

    draw_tab_row(gModeTabs, gModeCount, mode_title, gMode, (tRgb)RGB_SECTION_PLUGIN, x, area.coord.y);
    draw_tab_row(gTabs, gModes[gMode].count, page_title, gPageOf[gMode], (tRgb)RGB_GREEN_ON, x, area.coord.y + TAB_ROW);
    tab_tips();
}

void panel_render(tRectangle area) {
    char               text[64];

    if (gModes == NULL) {
        return;
    }
    draw_tabs(area);
    layout(area);

    const tPanelPage * page = current_page();

    if ((page != NULL) && (page->drawPage != NULL)) {
        page->drawPage((tRectangle){{area.coord.x + MARGIN_X, area.coord.y + TAB_TO_PAGE}, {area.size.w - (2.0 * MARGIN_X), area.size.h - TAB_TO_PAGE}});
    }

    // section titles over their controls
    for (uint32_t i = 0; i < gPlacedCount; i++) {
        const tPlaced * pc = &gPlaced[i];

        if ((i == 0) || (gPlaced[i - 1].section != pc->section)) {
            double w = (pc->section->count + ((pc->section->envelope != NULL) ? ENV_COLUMNS : 0)) * CONTROL_W;
            double y = pc->dial.coord.y - HEADING_TO_DIAL;

            set_rgb_colour((tRgb)RGB_WHITE);
            render_text(mainArea, (tRectangle){{pc->x, y}, {0.0, 12.0}}, pc->section->title);
            set_rgb_colour((tRgb)RGB_GREY_5);
            render_line(mainArea, (tCoord){pc->x, y + 15.0}, (tCoord){pc->x + w - 6.0, y + 15.0}, 1.0);
        }
    }

    for (uint32_t e = 0; (e < gEnvCount) && (gHost.envelope != NULL); e++) {   // notes §8
        int  hover  = (gEnvGrabbed < 0) ? synthlib_envelope_hit(gEnvRect[e], gEnvSection[e]->envelope, gHost.envelope, gPointer) : -1;
        tRgb colour = gUnavailable[gMode] ? (tRgb)RGB_PANEL_UNAVAILABLE : gEnvSection[e]->colour;

        synthlib_envelope_draw(gEnvRect[e], gEnvSection[e]->envelope, gHost.envelope, colour, hover, (gEnvGrabbed == (int)e) ? gEnvPoint : -1);
        tip(gEnvRect[e], "", gEnvSection[e]->title, "", "How the envelope moves through a note. Its points drag, and set the dials beside it.");
    }

    for (uint32_t i = 0; i < gPlacedCount; i++) {
        const tPlaced *       pc     = &gPlaced[i];
        const tPanelControl * c      = pc->control;
        tRgb                  colour = gUnavailable[gMode] ? (tRgb)RGB_PANEL_UNAVAILABLE : pc->section->colour;
        tRectangle            button = button_rect(pc);

        set_rgb_colour((tRgb)RGB_GREY_7);
        fitted_text(pc->x, pc->dial.coord.y - 14.0, c->label);
        value_text(c, text, sizeof(text));

        if (is_toggle(c) && (off_name(c->names[0]) || off_name(c->names[1]))) {   // notes §2
            bool on  = !off_name(c->names[step_of(c)]);
            tRgb lit = on ? colour : synthlib_button_off_colour(colour);

            lit = synthlib_button_held(pc) ? synthlib_button_held_colour(lit) : lit;
            fitted_button(button, text, lit, on ? (tRgb)RGB_BLACK : (tRgb)RGB_PANEL_OFF_TEXT);
        } else if (c->kind == ePanelChoice) {
            fitted_button(button, text, synthlib_button_held(pc) ? synthlib_button_held_colour(colour) : colour, (tRgb)RGB_BLACK);
        } else {
            render_dial(mainArea, pc->dial, (uint32_t)step_of(c), (uint32_t)c->steps + 1u, 0, colour);
            set_rgb_colour((tRgb)RGB_WHITE);
            fitted_text(pc->x, pc->dial.coord.y + DIAL_SIZE + 6.0, text);
        }

        if (gHost.help != NULL) {
            tip(control_area(pc), pc->section->title, c->label, text, gHost.help(pc->section->title, c->label));
        }
    }
}

// notes §6: a choice answers on its button, a dial on its whole column
static const tPlaced * hit(tCoord at) {
    for (uint32_t i = 0; i < gPlacedCount; i++) {
        const tPlaced * pc = &gPlaced[i];

        if (pc->control->kind == ePanelChoice) {
            if (within_rectangle(at, draw_button_bounds(button_rect(pc)))) {
                return pc;
            }
            continue;
        }

        if ((at.x >= pc->x) && (at.x < (pc->x + CONTROL_W)) && (at.y >= (pc->dial.coord.y - 16.0)) && (at.y < (pc->dial.coord.y + DIAL_SIZE + 20.0))) {
            return pc;
        }
    }

    return NULL;
}

static void menu_action(int index) {
    if (gMenuFor != NULL) {
        set_from_user(gMenuFor, (gMenuFor->steps > 0) ? ((double)gContextMenu.items[index].param / gMenuFor->steps) : 0.0);
    }
    gMenuFor = NULL;
}

static void open_list(const tPlaced * pc) {
    const tPanelControl * c     = pc->control;
    uint32_t              count = (uint32_t)c->steps + 1u;

    count             = (count > MENU_MAX) ? MENU_MAX : count;

    for (uint32_t i = 0; i < count; i++) {
        gMenuItems[i] = (tMenuItem){
            .label = c->names[i], .colour = pc->section->colour, .action = menu_action, .param = i
        };
    }

    gMenuItems[count] = (tMenuItem){
        0
    };
    gMenuFor          = c;
    open_context_menu(below_rect(draw_button_bounds(button_rect(pc))), gMenuItems, (count + MENU_ROWS - 1) / MENU_ROWS, MENU_CELL_W);
}

static bool double_clicked(const void * control) {
    double now   = now_seconds();
    bool   again = (control == gLastPressed) && ((now - gLastPressAt) < DOUBLE_CLICK_S);

    gLastPressed = control;
    gLastPressAt = now;
    return again;
}

bool panel_press(tCoord at) {
    for (uint32_t m = 0; m < gModeCount; m++) {
        if (within_rectangle(at, draw_button_bounds(gModeTabs[m]))) {
            synthlib_button_press(&gModeTabs[m]);
            return true;
        }
    }

    for (uint32_t p = 0; p < gModes[gMode].count; p++) {
        if (within_rectangle(at, draw_button_bounds(gTabs[p]))) {
            synthlib_button_press(&gTabs[p]);
            return true;
        }
    }

    const tPanelPage * page = current_page();

    if ((page != NULL) && (page->press != NULL) && page->press(at)) {   // notes §9
        gPageGrabbed = true;
        return true;
    }

    for (uint32_t e = 0; (e < gEnvCount) && (gHost.envelope != NULL) && !gUnavailable[gMode]; e++) {   // notes §8
        int point = synthlib_envelope_hit(gEnvRect[e], gEnvSection[e]->envelope, gHost.envelope, at);

        if (point >= 0) {
            gEnvGrabbed = (int)e;
            gEnvPoint   = point;
            gEnvGrabAt  = at;
            synthlib_request_redraw();
            return true;
        }
    }

    const tPlaced *    pc   = hit(at);

    if (pc == NULL) {
        return false;
    }

    if (gUnavailable[gMode]) {   // notes §7
        if (gHost.unavailable != NULL) {
            gHost.unavailable();
        }
        return true;
    }

    if (is_toggle(pc->control)) {   // flips on the release
        synthlib_button_press(pc);
        return true;
    }

    if (pc->control->kind == ePanelChoice) {
        open_list(pc);
        gOpeningClick = true;
        gOpeningAt    = at;
        return true;
    }

    if (double_clicked(pc->control)) {
        set_from_user(pc->control, pc->control->initial);
        return true;
    }
    gGrabbed   = pc->control;
    gGrabValue = gValue[pc->control->id];
    gGrabFrom  = at;
    return true;
}

// notes §3
void panel_drag(tCoord at) {
    if (gPageGrabbed) {
        const tPanelPage * page = current_page();

        if ((page != NULL) && (page->drag != NULL)) {
            page->drag(at);
        }
        return;
    }

    if (gEnvGrabbed >= 0) {   // notes §8
        tEnvEdit edits[2];
        int      n = synthlib_envelope_drag(gEnvRect[gEnvGrabbed], gEnvSection[gEnvGrabbed]->envelope, gHost.envelope, gEnvPoint, gEnvGrabAt,
                                            at, shift_modifier_held(), edits);

        for (int k = 0; k < n; k++) {
            const tPanelControl * c = control_by_id(edits[k].paramId);

            if ((c != NULL) && (edits[k].normalized != gValue[c->id])) {
                set_from_user(c, edits[k].normalized);
            }
        }

        return;
    }

    if (gGrabbed == NULL) {
        return;
    }
    double scale   = shift_modifier_held() ? DRAG_FINE : 1.0;
    double value   = gGrabValue + (((gGrabFrom.y - at.y) / DRAG_PIXELS) * scale);

    gGrabValue = (value < 0.0) ? 0.0 : ((value > 1.0) ? 1.0 : value);
    gGrabFrom  = at;

    double stepped = (gGrabbed->steps > 0) ? (round(gGrabValue * gGrabbed->steps) / gGrabbed->steps) : gGrabValue;

    if (stepped != gValue[gGrabbed->id]) {
        set_from_user(gGrabbed, stepped);
    }
}

// notes §4: the release of the press that opened a list is not a choice, unless it moved onto the list
bool panel_release_opening(tCoord at) {
    bool opening = gOpeningClick;

    gOpeningClick = false;
    return opening && (fabs(at.x - gOpeningAt.x) <= OPENING_SLOP) && (fabs(at.y - gOpeningAt.y) <= OPENING_SLOP);
}

void panel_release(tCoord at) {
    if (gPageGrabbed) {
        const tPanelPage * page = current_page();

        gPageGrabbed = false;

        if ((page != NULL) && (page->release != NULL)) {
            page->release(at);
        }
        synthlib_request_redraw();
        return;
    }
    const void * held = synthlib_button_release();

    gGrabbed    = NULL;
    gEnvGrabbed = -1;
    gEnvPoint   = -1;

    for (uint32_t m = 0; m < gModeCount; m++) {
        if ((held == &gModeTabs[m]) && synthlib_button_clicked(held, &gModeTabs[m], draw_button_bounds(gModeTabs[m]), at)) {
            gMode = m;
            synthlib_request_redraw();
            return;
        }
    }

    for (uint32_t p = 0; p < gModes[gMode].count; p++) {
        if ((held == &gTabs[p]) && synthlib_button_clicked(held, &gTabs[p], draw_button_bounds(gTabs[p]), at)) {
            gPageOf[gMode] = p;
            synthlib_request_redraw();
            return;
        }
    }

    for (uint32_t i = 0; i < gPlacedCount; i++) {
        const tPlaced * pc = &gPlaced[i];

        if ((held == pc) && (hit(at) == pc)) {
            set_from_user(pc->control, (step_of(pc->control) > 0) ? 0.0 : 1.0);
            return;
        }
    }

    synthlib_request_redraw();
}
