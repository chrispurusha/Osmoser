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
#ifndef __GRAPHICS_H__
#define __GRAPHICS_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void init_graphics(void);
void do_graphics_loop(void);
void clean_up_graphics(void);
void wake_graphics(void);
#define OSMOSER_TEMPLATE_SUBTRACTIVE    (0)
#define OSMOSER_TEMPLATE_FM             (1)
#define OSMOSER_TEMPLATE_DRUM           (2)

// sends a template with every control at its default, re-reads, and sends once more if it did not all land
void osmoser_send_fresh_template(uint32_t which);
void osmoser_read_preset(void);              // asks for the configuration, with the transfer pop-up
void osmoser_watch_read(void);               // the pop-up for a configuration request just sent
void osmoser_connect(const char * portName); // NULL: the instrument\'s own port, found by name

#ifdef __cplusplus
}
#endif

#endif // __GRAPHICS_H__
