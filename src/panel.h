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

#ifndef __PANEL_H__
#define __PANEL_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "synthlibTypes.h"
#include "envelopeView.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PANEL_MAX_CONTROLS    (768)   // each template editor has its own range (graphics.c notes §22)

typedef enum {
    ePanelDial = 0,
    ePanelChoice              // two entries flip on a click; three or more open a list
} tPanelControlKind;

typedef struct {
    uint32_t            id;      // below PANEL_MAX_CONTROLS
    const char *        label;
    tPanelControlKind   kind;
    int32_t             steps;   // a dial's last step; a choice's entries - 1
    const char *const * names;   // a choice's entries
    double              initial; // normalized; also what a double-click goes back to
} tPanelControl;

typedef struct {
    const char *          title;
    tRgb                  colour;
    const tPanelControl * controls;
    uint32_t              count;
    const tEnvelope *     envelope;   // notes §8: drawn beside the controls, its points dragged; NULL for none
} tPanelSection;

typedef struct {
    const char *          title;
    const tPanelSection * sections;
    uint32_t              count;
    void (*drawPage)(tRectangle area);   // a page with no controls draws itself
    bool (*press)(tCoord at);            // notes §9: and takes its own mouse; true if the press is its
    void (*drag)(tCoord at);
    void (*release)(tCoord at);
    void (*hover)(tCoord at);
} tPanelPage;

// A mode is a top-row tab (SUBTRACTIVE, HAKEN); its pages are the tabs under it (OSC, FILTER, GLOBAL)
typedef struct {
    const char *       title;
    const tPanelPage * pages;
    uint32_t           count;
} tPanelMode;

typedef struct {
    void (*changed)(uint32_t id, double normalized);
    bool (*text)(uint32_t id, double normalized, char * out, size_t size); // false: the step, or the choice's name
    void (*unavailable)(void);                                             // a control was pressed while the mode is unavailable
    const tEnvValues * envelope;                                           // notes §8: how the envelopes read their dials
    const char * (*help)(const char * section, const char * label);        // notes §11: a control's words, NULL for none
    const char * (*tabHelp)(const char * mode, const char * page);         // page NULL: the mode's own tab
} tPanelHost;

void panel_init(const tPanelMode * modes, uint32_t count, const tPanelHost * host);
void panel_render(tRectangle area);
bool panel_press(tCoord coord);
void panel_drag(tCoord coord);
void panel_release(tCoord coord);
bool panel_release_opening(tCoord coord);   // true for the release of the press that opened a list
bool panel_dragging(void);
void panel_hover(tCoord coord);             // notes §8
double panel_value(uint32_t id);
void panel_set_value(uint32_t id, double normalized);
void panel_reset(void);                                  // every control to its initial value
void panel_reset_mode(uint32_t mode);                    // the controls of one mode
uint32_t panel_mode(void);
uint32_t panel_page(void);                               // within the current mode
void panel_show(uint32_t mode, uint32_t page);
void panel_set_available(uint32_t mode, bool available); // notes §7: grey, and a press asks the host instead

#ifdef __cplusplus
}
#endif

#endif // __PANEL_H__
