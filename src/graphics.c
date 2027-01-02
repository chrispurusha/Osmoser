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

#include <math.h>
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
#include "synthlibUpdate.h"
#include "geometry.h"
#include "utilsGraphics.h"
#if defined (__linux__)
#include "synthlibFontLinux.h"
#endif
#include "contextMenu.h"
#include "buttonPress.h"
#include "inputState.h"
#include "panel.h"
#include "subtractive.h"
#include "hakenMidi.h"
#include "alertDialog.h"
#include "fileBrowser.h"
#include "transfer.h"
#include "hakenEditor.h"
#include "hakenPages.h"
#include "hakenPresets.h"
#include "fm.h"
#include "drum.h"
#include "osmoserHelp.h"
#include "prefs.h"
#include "tooltip.h"

#define MARGIN_X    (16.0)
#define TITLE_Y     (30.0)
#define STATUS_X    (140.0)


#define TABS_Y      (56.0)
#define TEXT_H      (12.0)


// notes §3: the pages are filled in at start; HAKEN first and shown at start (owner, 2026-12-18)
#define MODE_HAKEN          (0)
#define MODE_SUBTRACTIVE    (1)
#define MODE_FM             (2)
#define MODE_DRUM           (3)

static tPanelMode             kModes[]     = {
    {"HAKEN",       NULL, 0},
    {"SUBTRACTIVE", NULL, 0},
    {"FM",          NULL, 0},
    {"DRUM",        NULL, 0},
};

// notes §22: the template editors, by mode (HAKEN has none)
static const tTemplate *const kTemplates[] = {NULL, &kSubtractiveTemplate, &kFmTemplate, &kDrumTemplate};
#define TEMPLATE_COUNT    (sizeof(kTemplates) / sizeof(kTemplates[0]))

static const tTemplate * template_of_mode(uint32_t mode) {
    return (mode < TEMPLATE_COUNT) ? kTemplates[mode] : NULL;
}

static uint32_t mode_of_template(const tTemplate * t) {
    for (uint32_t k = 0; k < TEMPLATE_COUNT; k++) {
        if (kTemplates[k] == t) {
            return k;
        }
    }

    return MODE_SUBTRACTIVE;
}

static const tTemplate * template_of_control(uint32_t id) {
    for (uint32_t k = 0; k < TEMPLATE_COUNT; k++) {
        if ((kTemplates[k] != NULL) && (id >= kTemplates[k]->firstControl) && (id < (kTemplates[k]->firstControl + kTemplates[k]->controlCount))) {
            return kTemplates[k];
        }
    }

    return NULL;
}

// notes §1, §22: which template's layout the edit buffer holds - NULL for none, or before the first reply
static const tTemplate * gHeld;
static const tTemplate * gSending = &kSubtractiveTemplate;   // the template of the last send, and its checks
static uint32_t          gSeenSerial;
static bool              gUnanswered;                        // notes §24: connected, and no configuration yet
static uint32_t          gSeenFormulaSerial;
static bool              gFormulasAsked;

// notes §20: the layout matters only to a template's own tab
static const char * state_text(void) {
    static char       text[64];
    const tTemplate * shown = template_of_mode(panel_mode());

    if ((shown == NULL) || (gSeenSerial == 0)) {
        return "";
    }

    if (gHeld == shown) {
        snprintf(text, sizeof(text), "  -  %s layout, editing", shown->name);
    } else {
        snprintf(text, sizeof(text), "  -  not %s %s layout", shown->article, shown->name);
    }
    return text;
}

// notes §10: a template send is checked by the next configuration reply, and sent once more if it did not land
#define CHECK_PAUSE_MS    (4000.0)   // notes §10
#define EMPTY_REASK_MS    (1500.0)   // notes §10a

// notes §10a: a read-back with no matrix cell at all - the instrument answered before it had settled
static bool matrix_empty(const tHakenPreset * p) {
    for (uint32_t r = 0; r < HAKEN_ROWS; r++) {
        for (uint32_t c = 0; c < HAKEN_COLUMNS; c++) {
            if (p->matrix[r][c] != 0) {
                return false;
            }
        }
    }

    return true;
}
static int          gTemplateChecks;     // replies still to check: 2 after a send, 1 after the retry
static int          gFormulaChecks;      // notes §12: rounds of formula checking still to do after a template
static bool         gFormulasVerifying;
static tHakenPreset gLastPreset;
static bool         gTemplatePending;    // a template was sent and has not yet been seen whole

// notes §16: how far a transfer to or from the instrument has got, for the pop-up
#define REPLY_TIMEOUT_S      (15.0)    // notes §16: from the request going out to the whole reply
#define ASK_AGAIN_S          (4.0)     // notes §24
#define FORMULA_TIMEOUT_S    (10.0)    // with no further formula coming back

typedef enum {
    eWatchNone = 0,
    eWatchUpload,
    eWatchDownload
} tWatchKind;

typedef enum {
    eWatchSending = 0,    // the send, the settling pause, the request, its reply
    eWatchFormulas        // formula replies (and, after an upload, the values going out first)
} tWatchStage;

static struct {
    tWatchKind  kind;
    tWatchStage stage;
    double      beganAt;
    uint64_t    sendFrom, sendTo;   // the current send, in haken_midi_scheduled() counts
    uint64_t    requestAt;          // the count once the configuration request is scheduled
    bool        requestGone;
    double      requestGoneAt;
    uint32_t    receivedAtRequest;
    uint32_t    round;              // 1, then 2 and 3 for what was missing
    uint8_t     formulas[HAKEN_FORMULAS];
    uint32_t    formulaCount;
    uint32_t    formulasBack;
    double      formulaAt;          // when the last formula came back, or the stage began
    uint32_t    formulasLost;       // notes §12: still wrong when the checks ran out
    double      valuesDueAt;        // notes §16: when the first value leaves, behind a pause still running
}               gWatch;

static uint32_t gReplySize;         // messages in the last whole configuration reply: the next one's estimate
static double   gVerifyAt;          // notes §17
static bool     gVerifyWanted;

static double now_s(void) {
    return glfwGetTime();
}

static void watch_request(void) {      // call straight after haken_midi_request_config()
    gWatch.stage       = eWatchSending;
    gWatch.requestAt   = haken_midi_scheduled();
    gWatch.requestGone = false;
}

static void watch_begin(tWatchKind kind, const char * title, uint64_t sendFrom) {
    if (!haken_midi_device().connected) {
        gWatch.kind = eWatchNone;
        transfer_begin(title);
        transfer_failed("No instrument connected: Instrument > Find Instrument.");
        return;
    }
    memset(&gWatch, 0, sizeof(gWatch));
    gWatch.kind     = kind;
    gWatch.beganAt  = now_s();
    gWatch.sendFrom = sendFrom;
    gWatch.sendTo   = haken_midi_scheduled();
    gWatch.round    = 1;
    transfer_begin(title);
}

static void watch_finish(bool ok, const char * text) {
    if (gWatch.kind != eWatchNone) {
        char line[160];

        snprintf(line, sizeof(line), "%s (%.1f s)", text, now_s() - gWatch.beganAt);
        ok ? transfer_done(line) : transfer_failed(line);
    }
    gWatch.kind = eWatchNone;
}

// notes §23: a send that cannot finish lets go of everything - nothing queued, no check, no mend still to come
static bool send_in_flight(void) {
    return (gWatch.kind == eWatchUpload) || gTemplatePending || (gFormulaChecks > 0) || gFormulasVerifying;
}

static void abandon_send(const char * text) {
    bool sending = send_in_flight();

    gTemplatePending   = false;
    gTemplateChecks    = 0;
    gFormulaChecks     = 0;
    gFormulasVerifying = false;
    gFormulasAsked     = false;

    if (sending) {
        haken_midi_flush();
    }
    watch_finish(false, text);
    synthlib_request_redraw();
}

// the upload's next round: what was missing has just been sent, from sendFrom on
static void watch_round(uint64_t sendFrom, uint64_t sendTo) {
    if (gWatch.kind == eWatchUpload) {
        gWatch.round++;
        gWatch.sendFrom = sendFrom;
        gWatch.sendTo   = sendTo;
    }
}

static void watch_formulas(const uint8_t * formulas, uint32_t count, uint64_t sendFrom, uint64_t sendTo) {
    gWatch.stage        = eWatchFormulas;
    gWatch.sendFrom     = sendFrom;
    gWatch.sendTo       = sendTo;
    memcpy(gWatch.formulas, formulas, count);
    gWatch.formulaCount = count;
    gWatch.formulasBack = 0;
    gWatch.formulaAt    = now_s();
}

// notes §16: a download is a configuration request the user would want to see answered
void osmoser_watch_read(void) {
    if ((gWatch.kind == eWatchUpload) || !haken_midi_device().connected) {
        return;                         // an upload's own read-backs are part of it
    }
    watch_begin(eWatchDownload, "Reading the preset from the Osmose", haken_midi_scheduled());
    gWatch.requestAt = haken_midi_scheduled();
    gWatch.sendFrom  = gWatch.requestAt;
}

void osmoser_read_preset(void) {
    haken_midi_request_config();
    osmoser_watch_read();
}

// notes §16: the size of a whole configuration reply, the estimate for the next
static void watch_reply_size(void) {
    tHakenDevice d = haken_midi_device();

    if ((gWatch.kind != eWatchNone) && gWatch.requestGone && (d.received > gWatch.receivedAtRequest)) {
        gReplySize = d.received - gWatch.receivedAtRequest;
    }
}

// a configuration reply has come in whole: a download is done, or goes on to the formulas
static void watch_reply(void) {
    tHakenDevice      d        = haken_midi_device();
    char              text[128];

    if (gWatch.kind != eWatchDownload) {
        return;
    }

    if ((gHeld != NULL) && gFormulasAsked) {
        uint8_t  formulas[HAKEN_FORMULAS];
        uint32_t count = gHeld->formulaList(formulas);

        watch_formulas(formulas, count, haken_midi_scheduled(), haken_midi_scheduled());
        return;
    }
    const tTemplate * shown    = template_of_mode(panel_mode());
    char              tail[64] = "";

    if ((shown != NULL) && (gHeld != shown)) {
        snprintf(tail, sizeof(tail), ": not %s %s layout", shown->article, shown->name);
    }
    snprintf(text, sizeof(text), "Read \"%s\"%s", (d.presetName[0] != '\0') ? d.presetName : "?", tail);
    watch_finish(true, text);
}

static uint32_t formulas_back(const tHakenPreset * p) {
    uint32_t back = 0;

    for (uint32_t i = 0; i < gWatch.formulaCount; i++) {
        back += p->formulaRead[gWatch.formulas[i]] ? 1 : 0;
    }

    return back;
}

static double send_fraction(uint64_t sent) {
    uint64_t total = gWatch.sendTo - gWatch.sendFrom;

    if (total == 0) {
        return 1.0;
    }
    return (sent <= gWatch.sendFrom) ? 0.0 : ((double)(sent - gWatch.sendFrom) / (double)total);
}

// notes §16: every loop - the stage, how far it has got, and the timeouts
static void follow_transfer(void) {
    static tHakenPreset preset;
    char                text[160];
    char                round[32] = "";
    uint64_t            sent      = haken_midi_sent();
    double              now       = now_s();

    if ((gVerifyAt > 0.0) && (now >= gVerifyAt)) {   // notes §17
        gVerifyAt     = 0.0;
        gVerifyWanted = true;
        haken_midi_request_config();
    }

    if (gWatch.kind == eWatchNone) {
        return;
    }

    if (!haken_midi_device().connected) {
        abandon_send("The instrument went away");
        return;
    }

    if (gWatch.round > 1) {
        snprintf(round, sizeof(round), "Round %u: ", (unsigned)gWatch.round);
    }
    bool                upload    = gWatch.kind == eWatchUpload;

    if (gWatch.stage == eWatchSending) {
        if (upload && (sent < gWatch.sendFrom)) {   // notes §16: queued behind what went before
            snprintf(text, sizeof(text), "%sWaiting for %llu earlier messages to go", round, (unsigned long long)(gWatch.sendFrom - sent));
            transfer_stage(text, 0.0);
        } else if (upload && (sent < gWatch.sendTo)) {
            snprintf(text, sizeof(text), "%sSending %s: %llu of %llu messages", round, (gWatch.round > 1) ? "what is missing" : "the layout",
                     (unsigned long long)(sent - ((sent < gWatch.sendFrom) ? sent : gWatch.sendFrom)), (unsigned long long)(gWatch.sendTo - gWatch.sendFrom));
            transfer_stage(text, send_fraction(sent));
        } else if (upload && (sent < gWatch.requestAt)) {
            double left = haken_midi_queue_seconds();

            snprintf(text, sizeof(text), "%sSent; letting the Osmose settle before checking (%.0f s)", round, left + 0.5);
            transfer_stage(text, 1.0 - (left / (CHECK_PAUSE_MS / 1000.0)));
        } else {
            uint32_t received = haken_midi_device().received;

            if (!gWatch.requestGone && (sent >= gWatch.requestAt)) {
                gWatch.requestGone       = true;
                gWatch.requestGoneAt     = now;
                gWatch.receivedAtRequest = received;
            }
            uint32_t got      = gWatch.requestGone ? (received - gWatch.receivedAtRequest) : 0;

            snprintf(text, sizeof(text), "%s%s: %u messages back", round, upload ? "Reading back to check" : "Reading the configuration", (unsigned)got);
            transfer_stage(text, (gReplySize > 0) ? ((got >= gReplySize) ? 0.97 : (0.97 * got / gReplySize)) : -1.0);

            if (gWatch.requestGone && ((now - gWatch.requestGoneAt) > REPLY_TIMEOUT_S)) {
                abandon_send((got == 0) ? "No reply from the Osmose" : "The Osmose's reply never finished");
            }
        }
        return;
    }

    if ((sent <= gWatch.sendFrom) && (now < gWatch.valuesDueAt)) {   // notes §16: not stuck - a pause runs first
        snprintf(text, sizeof(text), "Waiting for the Osmose before sending the values (%.0f s)", ceil(gWatch.valuesDueAt - now));
        transfer_stage(text, 0.0);
        gWatch.formulaAt = now;
        return;
    }

    if (sent < gWatch.sendFrom) {   // notes §16: queued behind what went before
        snprintf(text, sizeof(text), "Waiting for %llu earlier messages to go", (unsigned long long)(gWatch.sendFrom - sent));
        transfer_stage(text, 0.0);
        gWatch.formulaAt = now;
        return;
    }

    if (sent < gWatch.sendTo) {
        snprintf(text, sizeof(text), "Sending the values: %llu of %llu messages", (unsigned long long)(sent - ((sent < gWatch.sendFrom) ? sent : gWatch.sendFrom)),
                 (unsigned long long)(gWatch.sendTo - gWatch.sendFrom));
        transfer_stage(text, send_fraction(sent));
        gWatch.formulaAt = now;
        return;
    }
    haken_midi_preset(&preset);
    uint32_t back = formulas_back(&preset);

    if (back != gWatch.formulasBack) {
        gWatch.formulasBack = back;
        gWatch.formulaAt    = now;
    }
    snprintf(text, sizeof(text), "%s formulas: %u of %u back", upload ? "Checking" : "Reading", (unsigned)back, (unsigned)gWatch.formulaCount);
    transfer_stage(text, (gWatch.formulaCount > 0) ? ((double)back / gWatch.formulaCount) : 1.0);

    if (!upload && !gFormulasAsked) {
        snprintf(text, sizeof(text), "Read \"%s\"", haken_midi_device().presetName);
        watch_finish(true, text);
    } else if (upload && (gFormulaChecks == 0) && !gFormulasVerifying) {
        if (gWatch.formulasLost > 0) {
            snprintf(text, sizeof(text), "In, but %u formulas still differed and were sent once more, unchecked", (unsigned)gWatch.formulasLost);
            watch_finish(false, text);
        } else {
            watch_finish(true, "Done: the layout is in and every formula checked");

            if (getenv("OSMOSER_TIMING") != NULL) {   // notes §17
                gVerifyAt = now + 3.0;
            }
        }
    } else if ((now - gWatch.formulaAt) > FORMULA_TIMEOUT_S) {
        snprintf(text, sizeof(text), "%u of %u formulas never came back", (unsigned)(gWatch.formulaCount - back), (unsigned)gWatch.formulaCount);
        abandon_send(text);
    }
}

// notes §24: the port to look for, "" for the instrument's own; and when the configuration was last asked for
static char   gPortWanted[HAKEN_PORT_MAX];
static double gAskedAt;

static bool connect_wanted(void) {
    if (!haken_midi_connect((gPortWanted[0] != '\0') ? gPortWanted : NULL)) {
        return false;
    }
    gUnanswered = true;
    gAskedAt    = glfwGetTime();
    return true;
}

void osmoser_connect(const char * portName) {
    snprintf(gPortWanted, sizeof(gPortWanted), "%s", (portName != NULL) ? portName : "");
    gHeld = NULL;                       // whatever the last port's instrument held

    if (connect_wanted()) {
        osmoser_watch_read();
    }
}

// notes §24: once a second - the instrument switched on, plugged in or gone since
static void follow_port(double now) {
    if (haken_midi_device().connected) {
        if (!haken_midi_port_present()) {
            fprintf(stderr, "Osmoser: the instrument's port has gone\n");
            haken_midi_disconnect();
            gHeld = NULL;
            synthlib_request_redraw();
        } else if (gUnanswered && ((now - gAskedAt) >= ASK_AGAIN_S) && (gWatch.kind == eWatchNone)) {   // still starting up
            haken_midi_request_config();
            gAskedAt = now;
        }
    } else if (connect_wanted()) {
        fprintf(stderr, "Osmoser: connected to %s\n", haken_midi_device().port);
        synthlib_request_redraw();
    }
}

// notes §11: the keepalive, and a re-read when the instrument announces another preset
static void keep_in_touch(void) {
    static double last;
    double        now = glfwGetTime();

    if ((now - last) >= 1.0) {
        last = now;
        follow_port(now);

        if (haken_midi_device().connected) {
            haken_midi_keepalive();
        }
    }

    if (haken_midi_preset_changed()) {
        osmoser_read_preset();   // notes §23
    }
}

// notes §21: with OSMOSER_TIMING, how many formulas and formula ids a send wrote
static void log_formula_counts(bool before) {
    static uint32_t formulas0, pairs0;
    static uint64_t scheduled0;
    uint32_t        formulas, pairs, whole;

    haken_formula_counts(&formulas, &pairs, &whole);

    if (before) {
        formulas0  = formulas;
        pairs0     = pairs;
        scheduled0 = haken_midi_scheduled();
    } else if (getenv("OSMOSER_TIMING") != NULL) {
        fprintf(stderr, "Osmoser: %u formulas, %u ids sent (whole: %u); %llu messages\n", formulas - formulas0, pairs - pairs0,
                (formulas - formulas0) * whole, (unsigned long long)(haken_midi_scheduled() - scheduled0));
    }
}

static void send_template(const tTemplate * t) {
    uint64_t from = haken_midi_scheduled();
    char     title[96];

    gSending         = t;
    log_formula_counts(true);
    t->sendTemplate();
    log_formula_counts(false);
    snprintf(title, sizeof(title), "Sending the %s template to the Osmose", t->name);
    watch_begin(eWatchUpload, title, from);
    haken_midi_pause(CHECK_PAUSE_MS);
    haken_midi_request_config();
    watch_request();
    gTemplateChecks  = 4;
    gTemplatePending = true;
}

// notes §15: a new sound - every control at its default, not what the panel last read from another sound
static void send_fresh_template(const tTemplate * t) {
    panel_reset_mode(mode_of_template(t));
    send_template(t);
}

void osmoser_send_fresh_template(uint32_t which) {
    send_fresh_template((which == OSMOSER_TEMPLATE_FM) ? &kFmTemplate : ((which == OSMOSER_TEMPLATE_DRUM) ? &kDrumTemplate : &kSubtractiveTemplate));
}

static const tTemplate * gReplaceWith;

static void on_replace_confirmed(bool confirmed) {
    if (confirmed && (gReplaceWith != NULL)) {
        send_fresh_template(gReplaceWith);
    }
}

// notes §18: an upload or block switch still going to the instrument, or its checks
static bool sending_to_instrument(void) {
    return send_in_flight();
}

// notes §18: until the layout is seen whole; the formula check after it runs with the panel live
static bool layout_in_flight(void) {
    return gTemplatePending || ((gWatch.kind == eWatchUpload) && (gWatch.stage != eWatchFormulas));
}

// notes §18: the panel greys while a send is in flight, so no switch or value lands on top of it
static void update_panel_available(void) {
    static int was = -1;
    int        now = 0;

    for (uint32_t k = 0; k < TEMPLATE_COUNT; k++) {
        if (kTemplates[k] != NULL) {
            bool available = (gHeld == kTemplates[k]) && !layout_in_flight();

            panel_set_available(k, available);
            now |= available ? (1 << k) : 0;
        }
    }

    if (now != was) {
        was = now;
        synthlib_request_redraw();
    }
}

static void on_unavailable_press(void) {
    const tTemplate * shown = template_of_mode(panel_mode());
    char              text[256];

    if ((shown != NULL) && haken_midi_device().connected && !gUnanswered && (gHeld != shown) && !sending_to_instrument()) {   // notes §18: not over a send in flight
        gReplaceWith = shown;
        snprintf(text, sizeof(text), "The Osmose is playing a sound that is not %s %s layout. Replace its edit buffer "
                 "with the %s template? Nothing is stored.", shown->article, shown->name, shown->name);
        show_confirm("Replace the sound?", text, "Replace", on_replace_confirmed);
    }
}

// notes §22: a control belongs to one template; the panel's calls go to it
static void on_control_changed(uint32_t id, double normalized) {
    const tTemplate * t = template_of_control(id);

    if (haken_pages_owns(id)) {
        haken_pages_changed(id, normalized);
    } else if (t != NULL) {
        t->changed(id, normalized);
    }
}

static bool on_control_text(uint32_t id, double normalized, char * out, size_t size) {
    const tTemplate * t = template_of_control(id);

    if (haken_pages_owns(id)) {
        return haken_pages_text(id, normalized, out, size);
    }
    return (t != NULL) && t->text(id, normalized, out, size);
}

static double env_value(uint32_t id, void * user) {
    const tTemplate * t = template_of_control(id);

    return ((t != NULL) && (t->envelope->value != NULL)) ? t->envelope->value(id, user) : panel_value(id);
}

static double env_seconds(uint32_t id, double normalized, void * user) {
    const tTemplate * t = template_of_control(id);

    return ((t != NULL) && (t->envelope->seconds != NULL)) ? t->envelope->seconds(id, normalized, user) : normalized;
}

static int32_t env_steps(uint32_t id, void * user) {
    const tTemplate * t = template_of_control(id);

    return ((t != NULL) && (t->envelope->steps != NULL)) ? t->envelope->steps(id, user) : 100;
}

static const tEnvValues kEnvValues = {env_value, env_seconds, NULL, env_steps, NULL};

// notes §12: once every formula of the layout has been read back, re-send any that differ from what was written
static void check_formulas(const tHakenPreset * p) {
    uint8_t              formulas[HAKEN_FORMULAS];
    uint32_t             count = gHeld->layoutFormulas(formulas);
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
            gWatch.formulaAt   = now_s();
        } else {
            gWatch.formulasLost = wrong;
        }
    } else {
        gFormulaChecks = 0;
        fprintf(stderr, "Osmoser: all %u formulas as written\n", (unsigned)count);
    }
}

// notes §7: a new configuration reply decides the page's state; formula replies fill in the rest
// notes §17: OSMOSER_TIMING=1 - a test aid: after an upload, does the instrument hold every value the panel sent?

static void verify_values(const tHakenPreset * p) {
    static double before[PANEL_MAX_CONTROLS];
    uint32_t      differ = 0;
    uint32_t      first = gHeld->firstControl, last = first + gHeld->controlCount;

    for (uint32_t id = first; id < last; id++) {
        before[id] = panel_value(id);
    }

    gHeld->readBack(p);

    for (uint32_t id = first; id < last; id++) {
        if (fabs(panel_value(id) - before[id]) > 0.01) {
            fprintf(stderr, "Osmoser: value check: control %u sent %.3f, holds %.3f\n", (unsigned)id, before[id], panel_value(id));
            differ++;
        }
        panel_set_value(id, before[id]);
    }

    fprintf(stderr, "Osmoser: value check: %u of %u controls differ\n", (unsigned)differ, (unsigned)gHeld->controlCount);
}

static void follow_edit_buffer(void) {
    static tHakenPreset preset;
    tHakenPreset *      p = &preset;

    haken_midi_preset(p);

    if (p->serial != gSeenSerial) {
        gSeenSerial = p->serial;
        gUnanswered = false;
        watch_reply_size();
        gLastPreset = *p;                 // notes §13: what a block switch is worked out against
        gHeld       = NULL;

        if (gTemplatePending) {           // notes §22: while ours is landing, only the one being sent
            gHeld = gSending->matchesIntended(p) ? gSending : NULL;
        } else {
            for (uint32_t k = 0; (k < TEMPLATE_COUNT) && (gHeld == NULL); k++) {
                gHeld = ((kTemplates[k] != NULL) && kTemplates[k]->matches(p)) ? kTemplates[k] : NULL;
            }
        }

        if (gHeld == NULL) {
            for (uint32_t k = 0; k < TEMPLATE_COUNT; k++) {
                if ((kTemplates[k] != NULL) && (!gTemplatePending || (kTemplates[k] == gSending))) {
                    fprintf(stderr, "Osmoser: not the %s layout: %s\n", kTemplates[k]->name, kTemplates[k]->mismatch());
                }
            }
        }

        if (gVerifyWanted && (gHeld != NULL) && !gTemplatePending) {
            gVerifyWanted = false;
            verify_values(p);
        }
        bool unasked = gTemplatePending && (gHeld == NULL) && (haken_midi_sent() < gWatch.requestAt);

        if (unasked) {   // notes §10b: the instrument's own report, mid-send - wait for the check
            fprintf(stderr, "Osmoser: a configuration came before the check was asked; waiting for the check\n");
        } else if (gTemplateChecks > 0) {
            gTemplateChecks--;

            if ((gHeld == NULL) && (gTemplateChecks > 0) && matrix_empty(p)) {   // notes §10a: not settled yet
                fprintf(stderr, "Osmoser: an empty matrix came back - asking again rather than mending\n");
                haken_midi_pause(EMPTY_REASK_MS);
                haken_midi_request_config();
                watch_request();
            } else if ((gHeld == NULL) && (gTemplateChecks > 0)) {   // incomplete: once more
                fprintf(stderr, "Osmoser: the template did not all land; sending what is missing\n");
                uint64_t from = haken_midi_scheduled();

                gSending->sendMissing(p);
                watch_round(from, haken_midi_scheduled());
                haken_midi_pause(CHECK_PAUSE_MS); // notes §10: ask once the routing cells have settled
                haken_midi_request_config();      // up to three rounds: each can meet a deaf spell of its own
                watch_request();
            } else {
                gTemplateChecks = 0;
            }
        }
        bool landed = false;

        if (gTemplatePending && (gHeld != NULL)) {   // notes §12: the cells are in; now the formulas
            gTemplatePending   = false;
            gFormulaChecks     = 2;
            landed             = true;
            haken_midi_flush();                                // notes §10b: a mend or pause still queued is not needed
            uint64_t from = haken_midi_scheduled();
            double   due  = now_s() + haken_midi_queue_seconds();

            gHeld->sendValues();                               // notes §10: the panel's values, not the instrument's back
            uint8_t  all[HAKEN_FORMULAS];

            watch_formulas(all, gHeld->layoutFormulas(all), from, haken_midi_scheduled());
            gWatch.valuesDueAt = due;
            fprintf(stderr, "Osmoser: the template is in; sending its values and checking its formulas\n");
        } else if (gTemplatePending && (gTemplateChecks == 0) && !unasked) {
            char text[96];

            snprintf(text, sizeof(text), "The layout did not all land after %u rounds: send it again", (unsigned)gWatch.round);
            abandon_send(text);   // notes §16, §23
        }
        update_panel_available();

        if ((gHeld != NULL) && !panel_dragging()) {
            uint8_t  formulas[HAKEN_FORMULAS];
            uint32_t count = 0;

            if (!landed && !send_in_flight()) {   // notes §10, §18: while ours goes in the panel holds the truth
                gHeld->readBack(p);
                count          = gHeld->formulaList(formulas);

                for (uint32_t i = 0; i < count; i++) {
                    haken_midi_request_formula(formulas[i]);
                }

                gFormulasAsked = true;
            }

            if (gFormulaChecks > 0) {   // notes §12: and every formula of the layout, to compare with what was written
                count              = gHeld->layoutFormulas(formulas);

                for (uint32_t i = 0; i < count; i++) {
                    haken_midi_request_formula(formulas[i]);
                }

                gFormulasVerifying = true;
            }
        }
        watch_reply();
        synthlib_request_redraw();
    }

    // notes §9: only the replies the read-back asked for - a formula edit is echoed as a reply too
    if (p->formulaSerial != gSeenFormulaSerial) {
        gSeenFormulaSerial = p->formulaSerial;

        if (gFormulasAsked && (gHeld != NULL) && !panel_dragging()) {
            gHeld->readBackFormulas(p);
            gFormulasAsked = !gHeld->formulasComplete(p);
            synthlib_request_redraw();
        }

        if (gFormulasVerifying && (gHeld != NULL)) {
            check_formulas(p);
        }
    }
}

static void draw_header(double width) {
    char            status[192];
    tHakenDevice    d = haken_midi_device();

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
    help_tip((tRectangle){{STATUS_X, TITLE_Y}, {get_text_width(status, TEXT_H, eNoCache), TEXT_H + 8.0}}, NULL,
             "The port in use, the instrument and the sound it is playing. On a template's tab, also whether that sound has its layout.");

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
        help_tip((tRectangle){{STATUS_X + get_text_width(status, TEXT_H, eNoCache) + 24.0, TITLE_Y}, {get_text_width(dsp, TEXT_H, eNoCache), TEXT_H + 8.0}}, NULL,
                 "How busy each of the instrument's three processors is. Near 100% it begins to drop voices: fewer voices or fewer parts bring it down.");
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
        const char * which = getenv("OSMOSER_TEMPLATE");   // notes §5
        bool         fm    = (which != NULL) && (strcmp(which, "fm") == 0);
        bool         drum  = (which != NULL) && (strcmp(which, "drum") == 0);

        send_template(fm ? &kFmTemplate : (drum ? &kDrumTemplate : &kSubtractiveTemplate));
    }
}

// Tooltips - notes §26
static bool   gHoverSet;   // OSMOSER_HAND's pointer, in place of the mouse
static tCoord gHoverAt;
static bool   gWasOver;
static double gDrawnAt;

static bool pointer_over(void) {
    return gHoverSet || (glfwGetWindowAttrib((GLFWwindow *)synthlib_window(), GLFW_HOVERED) != 0);
}

static void begin_tooltips(void) {
    tCoord at = gHoverAt;

    if (!gHoverSet) {
        synthlib_mouse_coord(&at);
    }
    gDrawnAt = now_s();
    gWasOver = pointer_over();
    tooltip_begin(gWasOver, at, gDrawnAt);
}

static bool tooltip_wants_frame(void) {   // one is due, or the pointer has come or gone
    double due = tooltip_due();

    return ((due >= 0.0) && ((now_s() - gDrawnAt) >= due)) || (tooltip_on() && (pointer_over() != gWasOver));
}

static double wait_seconds(void) {
    double due = tooltip_due();

    return ((due >= 0.0) && (due < 0.25)) ? (due + 0.01) : 0.25;
}

static void render_frame(void) {
    double width  = (double)get_render_width() / gGlobalGuiScale;
    double height = (double)get_render_height() / gGlobalGuiScale;

    render_backend_clear((tRgb)RGB_BACKGROUND_GREY);
    begin_tooltips();
    draw_header(width);
    panel_render((tRectangle){{0.0, TABS_Y}, {width, height - TABS_Y}});
    render_menu_bar(gAppMenuBar, app_menu_bar_rect());

    if (gContextMenu.active || synthlib_popups_modal_active()) {
        tooltip_cover();
    }
    tooltip_draw(width, height, 0.0);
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

    if ((button == mouseButtonLeftDown) || (button == mouseButtonLeftUp)) {
        tooltip_pressed(button == mouseButtonLeftDown);
    }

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
        if ((gContextMenu.active || synthlib_popups_modal_active()) && !panel_release_opening(coord) && synthlib_popups_dispatch_click(coord, button)) {
            synthlib_request_redraw();
            return;
        }
        panel_release(coord);
    }
    synthlib_request_redraw();
}

static void on_cursor(tCoord coord) {
    if (tooltip_on() && !panel_dragging()) {
        synthlib_request_redraw();
    }

    if (handle_file_browser_mouse_move(coord)) {
        synthlib_request_redraw();
    } else if (panel_dragging()) {
        panel_drag(coord);
    } else if (gContextMenu.active) {
        update_context_menu_hover();
        synthlib_request_redraw();
    } else {
        update_menu_bar_hover(gAppMenuBar, app_menu_bar_rect());
        panel_hover(coord);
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
        return;
    }

    if (haken_editor_key(key, mods, action)) {
        synthlib_request_redraw();
    }
}

static void on_char(unsigned int codepoint) {
    if (synthlib_popups_dispatch_char(codepoint) || synthlib_popups_modal_active() || gContextMenu.active) {
        synthlib_request_redraw();
        return;
    }

    if (haken_editor_char(codepoint)) {
        synthlib_request_redraw();
    } else if (tooltip_key(codepoint)) {   // notes §26: last, so a cell being typed in has it first
        prefs_set_int(OSMOSER_PREF_TIPS, tooltip_on() ? 1 : 0);
        synthlib_request_redraw();
    }
}

// notes §25: OSMOSER_HAND="click x y;drag x y x2 y2;hover x y;key a;wait 2" - a hand on the panel, a step each half second
static void hand_if_asked(void) {
    static const char * next;
    static double       due;
    static bool         begun;
    double              x, y, toX, toY, seconds;
    char                c;

    if (!begun) {
        begun = true;
        next  = getenv("OSMOSER_HAND");
        due   = glfwGetTime() + 6.0;
    }

    if ((next == NULL) || (glfwGetTime() < due)) {
        return;
    }
    due  = glfwGetTime() + 0.5;

    if (sscanf(next, "click %lf %lf", &x, &y) == 2) {
        on_mouse_button((tCoord){x, y}, mouseButtonLeftDown, 0);
        on_mouse_button((tCoord){x, y}, mouseButtonLeftUp, 0);
    } else if (sscanf(next, "drag %lf %lf %lf %lf", &x, &y, &toX, &toY) == 4) {
        on_mouse_button((tCoord){x, y}, mouseButtonLeftDown, 0);
        on_cursor((tCoord){(x + toX) / 2.0, (y + toY) / 2.0});
        on_cursor((tCoord){toX, toY});
        on_mouse_button((tCoord){toX, toY}, mouseButtonLeftUp, 0);
    } else if (sscanf(next, "hover %lf %lf", &x, &y) == 2) {
        gHoverSet = true;
        gHoverAt  = (tCoord){
            x, y
        };
    } else if (sscanf(next, "key %c", &c) == 1) {
        on_char((unsigned int)c);
    } else if (sscanf(next, "wait %lf", &seconds) == 1) {
        due += seconds;
    }
    next = strchr(next, ';');
    next = (next != NULL) ? (next + 1) : NULL;
    synthlib_request_redraw();
}

static void on_scroll(double dx, double dy) {
    (void)dx;

    if (synthlib_popups_dispatch_scroll(dy) || haken_presets_scroll(dy)) {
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
#if defined (_WIN32)
    static const char * paths[] = {"C:/Windows/Fonts/arial.ttf", "C:/Windows/Fonts/segoeui.ttf", NULL};
#elif defined (__linux__)
    const char *        paths[] = {synthlib_linux_font_path(), NULL};
#else
    static const char * paths[] = {"/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Helvetica.ttc", NULL};
#endif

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
            .character     = on_char,
            .scroll        = on_scroll,
            .windowFocus   = on_focus,
            .windowRefresh = on_refresh,
        },
    }, NULL);

    glfwSetWindowSize((GLFWwindow *)synthlib_window(), TARGET_FRAME_BUFF_WIDTH / 2, TARGET_FRAME_BUFF_HEIGHT / 2);
    init_font();
    kModes[MODE_HAKEN].pages       = kHakenEditorPages;
    kModes[MODE_HAKEN].count       = kHakenEditorPageCount;
    kModes[MODE_SUBTRACTIVE].pages = kSubtractivePages;
    kModes[MODE_SUBTRACTIVE].count = kSubtractivePageCount;
    kModes[MODE_FM].pages          = kFmPages;
    kModes[MODE_FM].count          = kFmPageCount;
    kModes[MODE_DRUM].pages        = kDrumPages;
    kModes[MODE_DRUM].count        = kDrumPageCount;
    haken_editor_init();
    panel_init(kModes, sizeof(kModes) / sizeof(kModes[0]), &(const tPanelHost){
        .changed = on_control_changed, .text = on_control_text, .unavailable = on_unavailable_press, .envelope = &kEnvValues,
        .help    = help_control, .tabHelp = help_tab,
    });
    transfer_init();
    panel_show(MODE_HAKEN, 1);              // the matrix; CONNECTIONS is the tab before it

    if (getenv("OSMOSER_PAGE") != NULL) {   // notes §19: a test aid, "mode,page"
        unsigned mode = 0, page = 0;

        sscanf(getenv("OSMOSER_PAGE"), "%u,%u", &mode, &page);
        panel_show(mode, page);
    }
}

void do_graphics_loop(void) {
    GLFWwindow * win = (GLFWwindow *)synthlib_window();

    synthlib_request_redraw();

    while (!synthlib_quit_requested() && !glfwWindowShouldClose(win)) {
        SYNTHLIB_UPDATE_TICK("Osmoser", "chrispurusha/Osmoser");
        synthlib_popups_tick();
        autosend_if_asked();
        update_panel_available();
        follow_edit_buffer();
        follow_transfer();

        for (uint32_t k = 0; k < TEMPLATE_COUNT; k++) {
            if (kTemplates[k] != NULL) {
                kTemplates[k]->tick();
            }
        }

        if ((gHeld != NULL) && (gHeld->silent != NULL) && !send_in_flight() && !layout_in_flight()) {
            gHeld->silent(haken_midi_silent_seconds());
        }
        haken_editor_tick();

        static bool laterDone = false;   // notes §5: a test aid - switch blocks or the algorithm once our layout is in

        if (!laterDone && (getenv("OSMOSER_BLOCKS_LATER") != NULL) && (gHeld != NULL) && !layout_in_flight()) {
            uint32_t later = (uint32_t)strtoul(getenv("OSMOSER_BLOCKS_LATER"), NULL, 0);

            laterDone = true;
            fprintf(stderr, "Osmoser: switching the layout (test)\n");

            if (gHeld == &kFmTemplate) {
                fm_set_algorithm(later);
            } else if (gHeld == &kSubtractiveTemplate) {
                subtractive_set_blocks(later);
                subtractive_request_layout_change();
            }
        }
        static bool setDone   = false; // notes §5: a test aid - move controls once our layout is in

        if (!setDone && (getenv("OSMOSER_SET_LATER") != NULL) && (gHeld != NULL) && !layout_in_flight()) {
            char   list[256];
            char * rest = list;
            char * item;

            setDone = true;
            snprintf(list, sizeof(list), "%s", getenv("OSMOSER_SET_LATER"));

            while ((item = strsep(&rest, ",")) != NULL) {
                unsigned id    = 0;
                double   value = 0.0;

                if ((sscanf(item, "%u=%lf", &id, &value) == 2) && (id < PANEL_MAX_CONTROLS)) {
                    fprintf(stderr, "Osmoser: setting control %u to %.3f (test)\n", id, value);
                    panel_set_value(id, value);
                    on_control_changed(id, value);
                }
            }

            if (!send_in_flight()) {
                haken_midi_request_config();
            }
        }

        for (uint32_t k = 0; k < TEMPLATE_COUNT; k++) {
            const tTemplate * t = kTemplates[k];

            if ((t == NULL) || send_in_flight() || !t->takeLayoutChange()) {   // a block or algorithm switched - notes §13, §18
                continue;
            }

            if (gHeld == t) {
                uint64_t from = haken_midi_scheduled();

                gSending         = t;
                log_formula_counts(true);
                t->changeLayout(&gLastPreset);
                log_formula_counts(false);
                watch_begin(eWatchUpload, "Changing the layout on the Osmose", from);
                haken_midi_pause(CHECK_PAUSE_MS);
                haken_midi_request_config();
                watch_request();
                gTemplateChecks  = 4;
                gTemplatePending = true;
            } else {
                send_template(t);
            }
        }

        keep_in_touch();

        if (synthlib_consume_redraw() || tooltip_wants_frame()) {
            render_frame();
            screenshot_if_asked();
        }
        glfwWaitEventsTimeout(wait_seconds());   // notes §2
        hand_if_asked();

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
