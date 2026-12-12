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
#include <stdlib.h>

#include "synthlibDefs.h"
#include "synthlibVersion.h"
#include "graphics.h"
#include "hakenMidi.h"
#include "misc.h"
#include "defs.h"
#include "prefs.h"
#include "utilsGraphics.h"

int main(int argc, char ** argv) {
    (void)argc;
    (void)argv;

    SYNTHLIB_APP_INIT();
    prefs_init("Osmoser");
    set_dial_style((prefs_get_int(OSMOSER_PREF_LOOK, (long)eDialStyleShaded) == (long)eDialStyleClassic) ? eDialStyleClassic : eDialStyleShaded);   // appMenuBar.c notes §1
    init_graphics();
    setup_main_menu();
    haken_midi_init(wake_graphics);

    if (haken_midi_connect(getenv("OSMOSER_PORT"))) {   // OSMOSER_PORT: a test aid, a port by (part of) its name
        osmoser_watch_read();
    }
    do_graphics_loop();

    clean_up_graphics();
    exit(EXIT_SUCCESS);
}
