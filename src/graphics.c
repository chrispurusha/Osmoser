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
// Notes: Docs/code-notes/graphics.c.md - "// notes §k" refers there.

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#define GL_SILENCE_DEPRECATION    1
#include <GLFW/glfw3.h>
#pragma clang diagnostic pop

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// notes §4
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include "../../SynthLib/ThirdParty/glfw/deps/stb_image_write.h"
#pragma clang diagnostic pop

#include "defs.h"
#include "graphics.h"
#include "appMenuBar.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "synthlibWindow.h"
#include "synthlibPopups.h"
#include "geometry.h"
#include "utilsGraphics.h"
#include "contextMenu.h"
#include "buttonPress.h"
#include "inputState.h"
#include "panel.h"
#include "subtractive.h"
#include "hakenMidi.h"
#include "alertDialog.h"

#define MARGIN_X    (16.0)
#define TITLE_Y     (30.0)
#define STATUS_X    (140.0)


#define TABS_Y      (56.0)
#define TEXT_H      (12.0)


static void draw_haken_placeholder(tRectangle area);

static const tPanelPage kHakenPages[] = {
    {"MATRIX",   NULL, 0, draw_haken_placeholder},
    {"FORMULAS", NULL, 0, draw_haken_placeholder},
    {"GLOBAL",   NULL, 0, draw_haken_placeholder},
};

static tPanelMode       kModes[]      = { // notes §3: the subtractive pages are filled in at start
    {"SUBTRACTIVE", NULL,                                                   0},
    {"HAKEN",       kHakenPages, sizeof(kHakenPages) / sizeof(kHakenPages[0])},
};

static void draw_haken_placeholder(tRectangle area) {
    set_rgb_colour((tRgb)RGB_GREY_7);
    render_text(mainArea, (tRectangle){area.coord, {0.0, TEXT_H}}, "The full EaganMatrix editor - the matrix, formulas and banks - will live here.");
    render_text(mainArea, (tRectangle){{area.coord.x, area.coord.y + 20.0}, {0.0, TEXT_H}}, "Not built yet: use the SUBTRACTIVE page, or the Haken Editor with Osmoser closed.");
}

// notes §1: what the edit buffer holds, as far as the SUBTRACTIVE page is concerned
typedef enum {
    eBufferUnknown = 0,   // no configuration reply yet
    eBufferOurs,          // our layout: the panel shows it and edits it
    eBufferOther          // something else: the page is grey, a touch offers the template
} tBufferState;

static tBufferState     gBuffer;
static uint32_t         gSeenSerial;
static uint32_t         gSeenFormulaSerial;
static bool             gFormulasAsked;

// notes §11: the keepalive, and a re-read when the instrument announces another preset
static void keep_in_touch(void) {
    static double last;
    double        now = glfwGetTime();

    if (haken_midi_device().connected && ((now - last) >= 1.0)) {
        haken_midi_keepalive();
        last = now;
    }

    if (haken_midi_preset_changed()) {
        haken_midi_request_config();
    }
}

static const char * state_text(void) {
    switch (gBuffer) {
        case eBufferOurs:  return "  -  subtractive layout, editing";

        case eBufferOther: return "  -  not a subtractive layout";

        default:           return "";
    }
}

// notes §10: a template send is checked by the next configuration reply, and sent once more if it did not land
#define CHECK_PAUSE_MS    (4000.0)   // notes §10
static int          gTemplateChecks;     // replies still to check: 2 after a send, 1 after the retry
static int          gFormulaChecks;      // notes §12: rounds of formula checking still to do after a template
static bool         gFormulasVerifying;
static tHakenPreset gLastPreset;
static bool         gTemplatePending;    // a template was sent and has not yet been seen whole

// notes §15: a new sound - every control at its default, not what the panel last read from another sound
void osmoser_send_fresh_template(void) {
    panel_reset();
    osmoser_send_template();
}

void osmoser_send_template(void) {
    subtractive_send_template();
    haken_midi_pause(CHECK_PAUSE_MS);
    haken_midi_request_config();
    gTemplateChecks  = 4;
    gTemplatePending = true;
}

static void on_replace_confirmed(bool confirmed) {
    if (confirmed) {
        osmoser_send_fresh_template();
    }
}

static void on_unavailable_press(void) {
    if (gBuffer == eBufferOther) {
        show_confirm("Replace the sound?", "The Osmose is playing a sound that is not a subtractive layout. Replace its edit buffer "
                     "with the subtractive template? Nothing is stored.", "Replace", on_replace_confirmed);
    }
}

// notes §12: once every formula of the layout has been read back, re-send any that differ from what was written
static void check_formulas(const tHakenPreset * p) {
    uint8_t              formulas[HAKEN_FORMULAS];
    uint32_t             count = subtractive_layout_formulas(formulas);
    uint32_t             wrong = 0;

    for (uint32_t i = 0; i < count; i++) {
        if (!p->formulaRead[formulas[i]]) {
            return;                       // not all back yet
        }
    }

    gFormulasVerifying = false;

    static tHakenMessage m;

    haken_message_clear(&m);

    for (uint32_t i = 0; i < count; i++) {
        if (!haken_formula_as_written(formulas[i], p->formula[formulas[i]])) {
            haken_formula_resend(&m, formulas[i]);
            wrong++;

            if (m.length > (HAKEN_MESSAGE_MAX - 400)) {
                haken_midi_send(&m);
                haken_message_clear(&m);
            }
        }
    }

    if (wrong > 0) {
        fprintf(stderr, "Osmoser: %u formulas did not land; sending them again\n", (unsigned)wrong);
        haken_midi_send(&m);
        gFormulaChecks--;

        if (gFormulaChecks > 0) {
            for (uint32_t i = 0; i < count; i++) {
                haken_midi_request_formula(formulas[i]);
            }

            gFormulasVerifying = true;
        }
    } else {
        gFormulaChecks = 0;
        fprintf(stderr, "Osmoser: all %u formulas as written\n", (unsigned)count);
    }
}

// notes §7: a new configuration reply decides the page's state; formula replies fill in the rest
static void follow_edit_buffer(void) {
    static tHakenPreset preset;
    tHakenPreset *      p = &preset;

    haken_midi_preset(p);

    if (p->serial != gSeenSerial) {
        gSeenSerial = p->serial;
        gLastPreset = *p;                 // notes §13: what a block switch is worked out against
        gBuffer     = (gTemplatePending ? subtractive_matches_intended(p) : subtractive_matches(p)) ? eBufferOurs : eBufferOther;

        if (gBuffer == eBufferOther) {
            fprintf(stderr, "Osmoser: not the subtractive layout: %s\n", subtractive_mismatch());
        }

        if (gTemplateChecks > 0) {
            gTemplateChecks--;

            if ((gBuffer == eBufferOther) && (gTemplateChecks > 0)) {   // incomplete: once more
                fprintf(stderr, "Osmoser: the template did not all land; sending what is missing\n");
                subtractive_send_missing(p);
                haken_midi_pause(CHECK_PAUSE_MS); // notes §10: ask once the routing cells have settled
                haken_midi_request_config();      // up to three rounds: each can meet a deaf spell of its own
            } else {
                gTemplateChecks = 0;
            }
        }
        bool landed = false;

        if (gTemplatePending && (gBuffer == eBufferOurs)) {   // notes §12: the cells are in; now the formulas
            gTemplatePending = false;
            gFormulaChecks   = 2;
            landed           = true;
            subtractive_send_values();                         // notes §10: the panel's values, not the instrument's back
            fprintf(stderr, "Osmoser: the template is in; sending its values and checking its formulas\n");
        } else if (gTemplatePending && (gTemplateChecks == 0)) {
            gTemplatePending = false;
        }
        panel_set_available(0, gBuffer == eBufferOurs);

        if ((gBuffer == eBufferOurs) && !panel_dragging()) {
            uint8_t  formulas[HAKEN_FORMULAS];
            uint32_t count = 0;

            if (!landed && !gTemplatePending) {   // notes §10: after our own template the panel already holds the truth
                subtractive_read_back(p);
                count          = subtractive_formula_list(formulas);

                for (uint32_t i = 0; i < count; i++) {
                    haken_midi_request_formula(formulas[i]);
                }

                gFormulasAsked = true;
            }

            if (gFormulaChecks > 0) {   // notes §12: and every formula of the layout, to compare with what was written
                count              = subtractive_layout_formulas(formulas);

                for (uint32_t i = 0; i < count; i++) {
                    haken_midi_request_formula(formulas[i]);
                }

                gFormulasVerifying = true;
            }
        }
        synthlib_request_redraw();
    }

    // notes §9: only the replies the read-back asked for - a formula edit is echoed as a reply too
    if (p->formulaSerial != gSeenFormulaSerial) {
        gSeenFormulaSerial = p->formulaSerial;

        if (gFormulasAsked && (gBuffer == eBufferOurs) && !panel_dragging()) {
            subtractive_read_back_formulas(p);
            gFormulasAsked = !subtractive_formulas_complete(p);
            synthlib_request_redraw();
        }

        if (gFormulasVerifying && (gBuffer == eBufferOurs)) {
            check_formulas(p);
        }
    }
}

static void draw_header(double width) {
    char            status[192];
    tHakenDevice    d        = haken_midi_device();

    set_rgb_colour((tRgb){0.95, 0.95, 0.97});
    render_text(mainArea, (tRectangle){{MARGIN_X, TITLE_Y}, {0.0, 18.0}}, WINDOW_TITLE);

    if (!d.connected) {
        snprintf(status, sizeof(status), "No instrument: connect it, close the Haken Editor, then Instrument > Find Instrument");
    } else if (!d.heard) {
        snprintf(status, sizeof(status), "%s: nothing heard yet", d.port);
    } else {
        snprintf(status, sizeof(status), "%s  |  %s, firmware %.2f  |  %s%s", d.port, (d.hardware[0] != '\0') ? d.hardware : "?", d.firmware,
                 (d.presetName[0] != '\0') ? d.presetName : "(reading)", state_text());
    }
    set_rgb_colour((tRgb)RGB_GREY_7);
    render_text(mainArea, (tRectangle){{STATUS_X, TITLE_Y + 4.0}, {0.0, TEXT_H}}, status);

    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    double          now      = (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
    bool            overload = (d.reducePolyAt > 0.0) && ((now - d.reducePolyAt) < 3.0); // notes §14

    if (d.connected && d.heard && (d.dspUsage[1] != 0)) {   // notes §14: how near the instrument is to dropping voices
        char    dsp[64];
        uint8_t most = d.dspUsage[1];

        for (int k = 2; k <= 3; k++) {
            most = (d.dspUsage[k] > most) ? d.dspUsage[k] : most;
        }

        snprintf(dsp, sizeof(dsp), overload ? "DSP %u / %u / %u %%  -  REDUCE POLYPHONY" : "DSP %u / %u / %u %%", d.dspUsage[1], d.dspUsage[2], d.dspUsage[3]);
        set_rgb_colour(((most >= 92) || overload) ? (tRgb){1.0, 0.45, 0.35}
                                                              : (tRgb)RGB_GREY_7);
        render_text(mainArea, (tRectangle){{STATUS_X + get_text_width(status, TEXT_H, eNoCache) + 24.0, TITLE_Y + 4.0}, {0.0, TEXT_H}}, dsp);
    }
    (void)width;
}

// notes §5: OSMOSER_AUTOSEND=1 sends the template once the instrument has answered
static void autosend_if_asked(void) {
    static bool  done  = false;
    tHakenDevice d     = haken_midi_device();

    const char * mode  = getenv("OSMOSER_AUTOSEND");
    bool         force = (mode != NULL) && (strcmp(mode, "force") == 0);   // send even over another layout

    if (!done && (mode != NULL) && d.heard && (gSeenSerial > 0) && (force || (gSeenFormulaSerial > 0))) {   // after the read-back
        done = true;

        if (getenv("OSMOSER_BLOCKS") != NULL) {   // notes §5: a test aid, the block mask
            subtractive_set_blocks((uint32_t)strtoul(getenv("OSMOSER_BLOCKS"), NULL, 0));
        }
        osmoser_send_template();
    }
}

static void render_frame(void) {
    double width  = (double)get_render_width() / gGlobalGuiScale;
    double height = (double)get_render_height() / gGlobalGuiScale;

    render_backend_clear((tRgb)RGB_BACKGROUND_GREY);
    draw_header(width);
    panel_render((tRectangle){{0.0, TABS_Y}, {width, height - TABS_Y}});
    render_menu_bar(gAppMenuBar, app_menu_bar_rect());
    synthlib_popups_render();
    render_present();
}

// notes §4: OSMOSER_SCREENSHOT=<path> writes the app's own frame whenever that file is missing
static void screenshot_if_asked(void) {
    static int   frames;
    const char * path   = getenv("OSMOSER_SCREENSHOT");

    if ((path == NULL) || (++frames < 8) || (access(path, F_OK) == 0)) {
        return;
    }
    int          w      = get_render_width();
    int          h      = get_render_height();
    uint8_t *    pixels = malloc((size_t)w * (size_t)h * 3);

    if ((pixels != NULL) && render_backend_read_pixels_rgb(0, 0, w, h, pixels)) {
        stbi_flip_vertically_on_write(1);
        stbi_write_png(path, w, h, 3, pixels, w * 3);
    }
    free(pixels);
}

static void on_mouse_button(tCoord coord, tMouseButton button, int mods) {
    set_modifier_state_from_glfw(mods);

    if (button == mouseButtonLeftDown) {
        if (synthlib_popups_dispatch_click(coord, button)) {
            synthlib_request_redraw();
            return;
        }

        if (gContextMenu.active) {
            close_context_menu();
        } else {
            panel_press(coord);
        }
    } else if (button == mouseButtonLeftUp) {
        // notes §6: a menu's choice is made on the release
        if ((gContextMenu.active || alert_dialog_active()) && !panel_release_opening(coord) && synthlib_popups_dispatch_click(coord, button)) {
            synthlib_request_redraw();
            return;
        }
        panel_release(coord);
    }
    synthlib_request_redraw();
}

static void on_cursor(tCoord coord) {
    if (panel_dragging()) {
        panel_drag(coord);
    } else if (gContextMenu.active) {
        update_context_menu_hover();
        synthlib_request_redraw();
    } else {
        update_menu_bar_hover(gAppMenuBar, app_menu_bar_rect());
    }
}

static void on_key(int key, int scancode, int action, int mods) {
    (void)scancode;
    set_modifier_state_from_glfw(mods);

    if (synthlib_popups_dispatch_key(key, mods, action)) {
        synthlib_request_redraw();
        return;
    }

    if ((action == GLFW_PRESS) && (key == GLFW_KEY_Q) && (mods & GLFW_MOD_SUPER)) {
        synthlib_request_quit();
    }
}

static void on_scroll(double dx, double dy) {
    (void)dx;

    if (synthlib_popups_dispatch_scroll(dy)) {
        synthlib_request_redraw();
    }
}

// notes §8: coming back to the window, the Osmose may be playing another sound
static void on_focus(bool focused) {
    if (focused) {
        haken_midi_request_config();
    }
}

static void on_refresh(void) {
    synthlib_request_redraw();
}

void wake_graphics(void) {
    synthlib_request_redraw();
    glfwPostEmptyEvent();
}

static int init_font(void) {
    static const char * paths[] = {"/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Helvetica.ttc", NULL};

    for (int i = 0; paths[i] != NULL; i++) {
        if (preload_glyph_textures(paths[i], 72.0)) {
            return 0;
        }
    }

    return -1;
}

void init_graphics(void) {
    char title[128];

    snprintf(title, sizeof(title), "%s - Build %s %s", WINDOW_TITLE, __DATE__, __TIME__);
    synthlib_popups_set_menu_bar(gAppMenuBar, app_menu_bar_rect);

    synthlib_window_create(&(tSynthLibWindowConfig){
        .title        = title,
        .targetWidth  = TARGET_FRAME_BUFF_WIDTH,
        .targetHeight = TARGET_FRAME_BUFF_HEIGHT,
        .dialMode     = eDialModeVertical,
        .theme        = (tSynthLibTheme){
            .topBarHeight   = TOP_BAR_HEIGHT,
            .orange1        = (tRgb)RGB_ORANGE_1,
            .orange2        = (tRgb)RGB_ORANGE_2,
            .greenOn        = (tRgb)RGB_GREEN_ON,
            .backgroundGrey = (tRgb)RGB_BACKGROUND_GREY,
        },
        .mouseCoord   = synthlib_mouse_coord,
        .handlers     = &(const tSynthLibInputHandlers){
            .mouseButton   = on_mouse_button,
            .cursorPos     = on_cursor,
            .key           = on_key,
            .scroll        = on_scroll,
            .windowFocus   = on_focus,
            .windowRefresh = on_refresh,
        },
    }, NULL);

    glfwSetWindowSize((GLFWwindow *)synthlib_window(), TARGET_FRAME_BUFF_WIDTH / 2, TARGET_FRAME_BUFF_HEIGHT / 2);
    init_font();
    kModes[0].pages = kSubtractivePages;
    kModes[0].count = kSubtractivePageCount;
    panel_init(kModes, sizeof(kModes) / sizeof(kModes[0]), &(const tPanelHost){
        .changed = subtractive_changed, .text = subtractive_text, .unavailable = on_unavailable_press,
    });
}

void do_graphics_loop(void) {
    GLFWwindow * win = (GLFWwindow *)synthlib_window();

    synthlib_request_redraw();

    while (!synthlib_quit_requested() && !glfwWindowShouldClose(win)) {
        synthlib_popups_tick();
        autosend_if_asked();
        follow_edit_buffer();
        subtractive_tick();

        static bool laterDone = false;   // notes §5: a test aid - switch blocks once our layout is in

        if (!laterDone && (getenv("OSMOSER_BLOCKS_LATER") != NULL) && (gBuffer == eBufferOurs) && !gTemplatePending && (gFormulaChecks == 0)) {
            laterDone = true;
            fprintf(stderr, "Osmoser: switching blocks (test)\n");
            subtractive_set_blocks((uint32_t)strtoul(getenv("OSMOSER_BLOCKS_LATER"), NULL, 0));
            subtractive_request_layout_change();
        }

        if (subtractive_take_layout_change()) {   // a block switched on or off - notes §13
            if (gBuffer == eBufferOurs) {
                subtractive_change_layout(&gLastPreset);
                haken_midi_pause(CHECK_PAUSE_MS);
                haken_midi_request_config();
                gTemplateChecks  = 4;
                gTemplatePending = true;
            } else {
                osmoser_send_template();
            }
        }
        keep_in_touch();

        if (synthlib_consume_redraw()) {
            render_frame();
            screenshot_if_asked();
        }
        glfwWaitEventsTimeout(0.25);   // notes §2

        if (getenv("OSMOSER_SCREENSHOT") != NULL) {
            synthlib_request_redraw();
        }
    }
}

void clean_up_graphics(void) {
    free_textures();
    glfwDestroyWindow((GLFWwindow *)synthlib_window());
    synthlib_set_window(NULL);
    glfwTerminate();
}
