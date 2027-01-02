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
// Notes: Docs/code-notes/hakenMidi.c.md - "// notes §k" refers there.

#ifndef __HAKEN_MIDI_H__
#define __HAKEN_MIDI_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hakenProtocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HAKEN_NAME_MAX    (64)
#define HAKEN_PORT_MAX    (64)

// What the instrument has told us, copied out under the lock
typedef struct {
    bool     connected;              // a port is open
    bool     heard;                  // something has arrived on it
    char     port[HAKEN_PORT_MAX];
    char     hardware[32];
    double   firmware;               // 0 until VersHi and VersLo have arrived
    char     presetName[HAKEN_NAME_MAX];
    uint32_t received;               // messages, for a sign of life
    double   reducePolyAt;           // notes §10: when the instrument last said "Reduce Polyphony" (CLOCK_MONOTONIC s)
    uint8_t  dspUsage[4];            // notes §10: percent per DSP 1..3, from the heartbeat (0: not reported)
} tHakenDevice;

#define HAKEN_ROWS            (17)
#define HAKEN_COLUMNS         (61)
#define HAKEN_MACROS          (49)    // 1..48 used: i..vi, m7..m48
#define HAKEN_FORMULAS        (45)    // 1..44 used: A..V, A'..V'

#define HAKEN_GRAPH_POINTS    (48)
#define HAKEN_TEXT_MAX        (258)

// notes §13: the bank property and convolution streams, as many bytes as arrived
typedef struct {
    uint8_t  bytes[HAKEN_GRAPH_POINTS];
    uint32_t length;
} tHakenBytes;

// notes §4: the edit buffer as the last configuration reply and formula replies described it
typedef struct {
    uint32_t    serial;                                // goes up each time a configuration reply completes
    uint8_t     matrix[HAKEN_ROWS][HAKEN_COLUMNS];     // 0: no connection; +64 muted (HakenMidi.h matDisBit)
    uint16_t    matDec[HAKEN_ROWS][HAKEN_COLUMNS];     // notes §13: a decimal constant's four digits, .0001 .. .9999
    char        conText[HAKEN_TEXT_MAX];
    tHakenBytes graph[3];                              // s_Graph, s_GraphO1, s_GraphO2
    tHakenBytes graphT[2];                             // s_GraphT0, s_GraphT1
    tHakenBytes kinetic;
    tHakenBytes biqSin;
    tHakenBytes conv;
    uint8_t     thumb[HAKEN_FORMULAS + 4][3];          // notes §13: s_Thumbnail by formula: lowest macro, SG/op, dimming
    bool        thumbKnown[HAKEN_FORMULAS + 4];
    uint8_t     matPoke[128];                          // s_Mat_Poke values by id
    uint8_t     grid;                                  // channel 16's tuning
    char        name[HAKEN_NAME_MAX];
    uint32_t    liveSerial;                            // notes §21: goes up with each channel 1 control, grid or property stream
    double      macro[HAKEN_MACROS];                   // as the instrument holds them: i..vi 0..1, m7.. -1..1
    uint8_t     ch1[128];                              // channel 1 controllers (Pre, Post, ReciMix, ...)
    uint8_t     formula[HAKEN_FORMULAS][128];          // s_Form_Poke values by formula and id
    bool        formulaRead[HAKEN_FORMULAS];
    uint32_t    formulaSerial;                         // goes up each time a formula reply completes
} tHakenPreset;

// notes §22: one preset of the instrument's lists
#define HAKEN_LIST_USER      (128)
#define HAKEN_LIST_SYSTEM    (2048)

typedef struct {
    char    name[34];
    char    tags[62];          // its category tags, "CL_PA_BG"
    uint8_t bankH, bankL, program;
} tHakenListed;

void haken_midi_init(void ( *wake )(void));
bool haken_midi_connect(const char * portName);           // NULL: the first port named haken, EaganMatrix or Continuum
void haken_midi_disconnect(void);
bool haken_midi_port_present(void);                       // notes §19: whether the connected port is still there
uint32_t haken_midi_port_names(char names[][HAKEN_PORT_MAX], uint32_t max);
bool haken_midi_send(const tHakenMessage * m);
void haken_midi_pause(double ms);       // delay whatever is sent next
uint64_t haken_midi_scheduled(void);    // notes §11: messages handed to haken_midi_send() so far
uint64_t haken_midi_sent(void);         // of those, the ones whose time has come
double haken_midi_queue_seconds(void);
void haken_midi_flush(void);            // until the last one scheduled (or the end of a pause) is due
void haken_midi_request_config(void);
void haken_midi_keepalive(void);        // "Editor is here", once a second
bool haken_midi_preset_changed(void);   // the instrument announced a new preset since last asked
tHakenDevice haken_midi_device(void);
double haken_midi_silent_seconds(void); // notes §20: since the last key came up, 0 while one is down
void haken_midi_preset(tHakenPreset * out);
void haken_midi_request_formula(uint8_t formula);
void haken_midi_request_properties(void);                 // the graphs and bank properties: notes §21
void haken_midi_request_list(bool system);                // notes §22
uint32_t haken_midi_list(bool system, tHakenListed * out, uint32_t max);
uint32_t haken_midi_list_serial(void);                    // goes up as names arrive and when a list ends
bool haken_midi_listing(void);
bool haken_midi_watched(double * value, double * age);    // notes §23: the last s_Float, and how long ago

#ifdef __cplusplus
}
#endif

#endif // __HAKEN_MIDI_H__
