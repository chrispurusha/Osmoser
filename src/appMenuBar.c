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
// Notes: Docs/code-notes/appMenuBar.c.md - "// notes §k" refers there.

#include <stdio.h>
#include <string.h>

#include "appMenuBar.h"
#include "defs.h"
#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "synthlibUpdate.h"
#include "synthlibVersion.h"
#include "alertDialog.h"
#include "geometry.h"
#include "utilsGraphics.h"
#include "contextMenu.h"
#include "hakenMidi.h"
#include "hakenEditor.h"
#include "hakenFile.h"
#include "hakenShared.h"
#include "panel.h"
#include "subtractive.h"
#include "graphics.h"
#include "prefs.h"
#include "tooltip.h"

#define MAX_PORTS    (16)

static char      gPortNames[MAX_PORTS][HAKEN_PORT_MAX];
static tMenuItem gPortItems[MAX_PORTS + 1];

static void action_quit(int index) {
    (void)index;
    synthlib_request_quit();
}

static void action_choose_port(int index) {
    uint32_t port = gContextMenu.items[index].param;

    if (port < MAX_PORTS) {
        osmoser_connect(gPortNames[port]);
    }
    synthlib_request_redraw();
}

static void action_find_instrument(int index) {
    (void)index;
    osmoser_connect(NULL);
    synthlib_request_redraw();
}

static void action_read(int index) {
    (void)index;
    osmoser_read_preset();
}

static void action_send_template(int index) {
    osmoser_send_fresh_template((uint32_t)gContextMenu.items[index].param);
}

static void action_open(int index) {
    (void)index;
    haken_file_open();
}

static void action_save(int index) {
    (void)index;
    haken_file_save();
}

static void action_presets(int index) {
    (void)index;
    panel_show(HAKEN_EDITOR_MODE, PAGE_PRESETS);
    synthlib_request_redraw();
}

static void open_file_menu(tCoord anchor) {
    static tMenuItem items[] = {
        {"Open Sound...",    (tRgb)RGB_GREY_3, action_open, 0, NULL, 0, 0.0, NULL},
        {"Save Sound As...", (tRgb)RGB_GREY_3, action_save, 0, NULL, 0, 0.0, NULL},
        {"Quit",             (tRgb)RGB_GREY_3, action_quit, 0, NULL, 0, 0.0, NULL},
        {NULL,               (tRgb)RGB_BLACK,  NULL,        0, NULL, 0, 0.0, NULL},
    };

    open_context_menu(anchor, items, 0, 0.0);
}

static void open_instrument_menu(tCoord anchor) {
    static tMenuItem items[8];
    uint32_t         count = haken_midi_port_names(gPortNames, MAX_PORTS);
    tHakenDevice     d     = haken_midi_device();

    for (uint32_t i = 0; i < count; i++) {
        bool current = d.connected && (strcmp(d.port, gPortNames[i]) == 0);

        gPortItems[i] = (tMenuItem){
            gPortNames[i], current ? (tRgb)RGB_GREEN_ON : (tRgb)RGB_GREY_3, action_choose_port, i, NULL, 0, 0.0, NULL
        };
    }

    gPortItems[count] = (tMenuItem){
        0
    };

    items[0]          = (tMenuItem){
        "Find Instrument", (tRgb)RGB_GREY_3, action_find_instrument, 0, NULL, 0, 0.0, NULL
    };
    items[1]          = (tMenuItem){
        "Port", (tRgb)RGB_GREY_3, NULL, 0, gPortItems, 0, 0.0, NULL
    };
    items[2]          = (tMenuItem){
        "Read Current Preset", (tRgb)RGB_GREY_3, action_read, 0, NULL, 0, 0.0, NULL
    };
    items[3]          = (tMenuItem){
        "Send Subtractive Template", (tRgb)RGB_GREY_3, action_send_template, OSMOSER_TEMPLATE_SUBTRACTIVE, NULL, 0, 0.0, NULL
    };
    items[4]          = (tMenuItem){
        "Send FM Template", (tRgb)RGB_GREY_3, action_send_template, OSMOSER_TEMPLATE_FM, NULL, 0, 0.0, NULL
    };
    items[5]          = (tMenuItem){
        "Send Drum Template", (tRgb)RGB_GREY_3, action_send_template, OSMOSER_TEMPLATE_DRUM, NULL, 0, 0.0, NULL
    };
    items[6]          = (tMenuItem){
        "Presets", (tRgb)RGB_GREY_3, action_presets, 0, NULL, 0, 0.0, NULL
    };
    items[7]          = (tMenuItem){
        0
    };
    open_context_menu(anchor, items, 0, 0.0);
}

static void action_look(int index) {
    tDialLook look = (tDialLook)gContextMenu.items[index].param;

    set_dial_look(look);
    prefs_set_int(OSMOSER_PREF_LOOK, (long)look);
    synthlib_request_redraw();
}

static void action_tooltips(int index) {
    (void)index;
    tooltip_turn(!tooltip_on());
    prefs_set_int(OSMOSER_PREF_TIPS, tooltip_on() ? 1 : 0);
    synthlib_request_redraw();
}

// notes §1: "* " marks the one in force, as the Alikes' Controls menus do
static void open_controls_menu(tCoord anchor) {
    static tMenuItem items[] = {
        {NULL, (tRgb)RGB_GREY_3, action_look,     eDialLookShaded,       NULL, 0, 0.0, NULL},
        {NULL, (tRgb)RGB_GREY_3, action_look,     eDialLookShadedSkirts, NULL, 0, 0.0, NULL},
        {NULL, (tRgb)RGB_GREY_3, action_tooltips,                     0, NULL, 0, 0.0, NULL},
        {NULL, (tRgb)RGB_BLACK,  NULL,                                0, NULL, 0, 0.0, NULL},
    };

    items[0].label = dial_look_label(eDialLookShaded);
    items[1].label = dial_look_label(eDialLookShadedSkirts);
    items[2].label = tooltip_menu_label();
    open_context_menu(anchor, items, 0, 0.0);
}

static void action_about(int index) {
    (void)index;
    show_alert("About", synthlib_about_text("Osmoser"));
}

static void action_check_for_updates(int index) {
    (void)index;
    synthlib_update_check_now();
}

static void open_help_menu(tCoord anchor) {
    static tMenuItem items[] = {
        {"Check for Updates...", (tRgb)RGB_GREY_3, action_check_for_updates, 0, NULL, 0, 0.0, NULL},
        {"About Osmoser...",     (tRgb)RGB_GREY_3, action_about,             0, NULL, 0, 0.0, NULL},
        {NULL,                   (tRgb)RGB_BLACK,  NULL,                     0, NULL, 0, 0.0, NULL},
    };

    open_context_menu(anchor, items, 0, 0.0);
}

tMenuBarItem gAppMenuBar[] = {
    {"File",       open_file_menu      },
    {"Instrument", open_instrument_menu},
    {"Controls",   open_controls_menu  },
    {"Help",       open_help_menu      },
    {NULL,         NULL                },
};

tRectangle app_menu_bar_rect(void) {
    return (tRectangle){{
                            0.0, 0.0
                        }, {
                            (get_render_width() / gGlobalGuiScale), MENU_BAR_HEIGHT
                        }
    };
}
