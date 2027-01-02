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

#if defined (_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <ctype.h>
#elif defined (__linux__)
#define _GNU_SOURCE    // strcasestr()
#include <alsa/asoundlib.h>
#else
#include <CoreMIDI/CoreMIDI.h>
#include <CoreFoundation/CoreFoundation.h>
#endif
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <strings.h>
#include <unistd.h>
#if !defined (_WIN32) && !defined (__linux__)
#include <mach/mach_time.h>
#endif

#include "hakenMidi.h"

#define STREAM_MAX          (512)
#define CC_ALL_SOUND_OFF    (120)
#define CC_ALL_NOTES_OFF    (123)
#define KEY_LOST_S          (30.0)          // notes §20
#define CC_SUSTAIN          (64)
#define SEND_GAP_MS         (send_gap_ms()) // notes §3: 0.8 ms; the Haken Editor's own pace is 1.1
#define SEND_PER_LIST       (32)            // messages per packet list, each with its own time stamp

#if defined (_WIN32)
static HMIDIIN          gSource;
static HMIDIOUT         gDest;
#elif defined (__linux__)
static snd_seq_t *      gSeqIn;  // notes §18: one sequencer client to read with, one to send with
static snd_seq_t *      gSeqOut;
static int              gInPort  = -1;
static int              gOutPort = -1;
static snd_seq_addr_t   gSourceAddr;
static snd_seq_addr_t   gDestAddr;
static bool             gSource; // connected from gSourceAddr
static bool             gDest;   // connected to gDestAddr
#else
static MIDIClientRef    gClient;
static MIDIPortRef      gInPort;
static MIDIPortRef      gOutPort;
static MIDIEndpointRef  gSource;
static MIDIEndpointRef  gDest;
#endif
static void             (*gWake)(void);

static pthread_mutex_t  gLock    = PTHREAD_MUTEX_INITIALIZER;
static tHakenDevice     gDevice;
static tHakenPreset     gPreset;   // under gLock

// receive-thread state for the preset being read
static tHakenPreset     gReading;
static bool             gInMatrix;
static bool             gConfigOpen;     // notes §16: a configuration reply has begun (MatOp 126)
static uint8_t          gRow, gCol;
static uint8_t          gLowBits;
static bool             gLowIsExtended;  // cc97 (m49..m90) rather than cc86
static uint8_t          gFormSel;
static uint8_t          gDecHi, gDecLo;  // notes §13: the digits for the next MatVal 49
static _Atomic bool     gPresetChanged;
static uint8_t          gDown[16][128];  // notes §20: the keys that are down
static uint32_t         gDownCount;
static bool             gPedalDown;
static _Atomic bool     gBusy;
static _Atomic double   gQuietFrom;

// notes §22: the preset lists; gListing and gItem are the receive thread's
static tHakenListed     gUser[HAKEN_LIST_USER];      // under gLock
static tHakenListed     gSystem[HAKEN_LIST_SYSTEM];
static uint32_t         gUserCount, gSystemCount;
static _Atomic int      gListing;                    // 0 no, 1 the user's, 2 the instrument's own
static _Atomic uint32_t gListSerial;
static tHakenListed     gItem;
static double           gFloat;                      // notes §23, under gLock
static double           gFloatAt = -1.0e9;

// receive-thread state, touched only by read_proc
static int              gStream  = -1;
static uint8_t          gStreamBytes[STREAM_MAX];
static uint32_t         gStreamLength;
static uint8_t          gVersHi;
static bool             gHaveVersHi;

static double seconds_now(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}

// notes §20
static void note_activity(void) {
    atomic_store(&gQuietFrom, seconds_now());
    atomic_store(&gBusy, (gDownCount > 0) || gPedalDown || gConfigOpen);
}

static void key(uint8_t channel, uint8_t note, bool down) {
    if (gDown[channel][note] != (uint8_t)down) {
        gDown[channel][note] = (uint8_t)down;
        gDownCount           = down ? (gDownCount + 1) : (gDownCount - 1);
    }
    note_activity();
}

static void keys_up(void) {
    memset(gDown, 0, sizeof(gDown));
    gDownCount = 0;
    note_activity();
}

static void keys_forgotten(void) {
    gPedalDown = false;
    keys_up();
}

double haken_midi_silent_seconds(void) {
    double quiet = seconds_now() - atomic_load(&gQuietFrom);

    return (atomic_load(&gBusy) && (quiet < KEY_LOST_S)) ? 0.0 : quiet;
}

static const char * hardware_name(uint8_t field) {
    static const char *const kNames[] = {
        "Unknown", "Continuum", "Continuum", "Continuum", "Continuum",          "ContinuuMini",
        "Osmose",  "Continuum", "Continuum", "Continuum", "EaganMatrix Module", "EaganMatrix Micro",
    };

    return (field < (sizeof(kNames) / sizeof(kNames[0]))) ? kNames[field] : "Unknown";
}

static void keep_bytes(tHakenBytes * into) {
    into->length = (gStreamLength < sizeof(into->bytes)) ? gStreamLength : (uint32_t)sizeof(into->bytes);
    memcpy(into->bytes, gStreamBytes, into->length);
}

// notes §23: 32 bits of IEEE float, six to a byte from the lowest
static void keep_float(void) {
    uint64_t bits = 0;
    uint32_t word;
    float    value;

    if (gStreamLength < 6) {
        return;
    }

    for (uint32_t i = 0; i < 6; i++) {
        bits |= (uint64_t)(gStreamBytes[i] & 63) << (6 * i);
    }

    word     = (uint32_t)bits;
    memcpy(&value, &word, sizeof(value));
    pthread_mutex_lock(&gLock);
    gFloat   = (value == value) ? (double)value : 0.0;
    gFloatAt = seconds_now();
    pthread_mutex_unlock(&gLock);
}

// notes §22: a listed preset's name or its text, of which only "C=" is kept
static void keep_listed(void) {
    char     text[STREAM_MAX + 1];
    uint32_t n = 0;

    for (uint32_t i = 0; i < gStreamLength; i++) {
        if (gStreamBytes[i] != 0) {
            text[n++] = (char)gStreamBytes[i];
        }
    }

    text[n] = '\0';

    if (gStream == kHakenStreamName) {
        gItem = (tHakenListed){
            0
        };
        snprintf(gItem.name, sizeof(gItem.name), "%s", text);
    } else if (gStream == kHakenStreamText) {
        haken_text_field(text, "C=", gItem.tags, sizeof(gItem.tags));
    }
}

static void list_item_done(uint8_t program) {
    bool system = atomic_load(&gListing) == 2;
    bool again  = false;          // one preset comes under each of its categories

    gItem.program = program;
    pthread_mutex_lock(&gLock);

    if (!system && (program < HAKEN_LIST_USER)) {
        gUser[program] = gItem;
        gUserCount     = (program >= gUserCount) ? (program + 1u) : gUserCount;
    } else if (system) {
        for (uint32_t i = 0; (i < gSystemCount) && !again; i++) {
            again = strcmp(gSystem[i].name, gItem.name) == 0;
        }

        if (!again && (gSystemCount < HAKEN_LIST_SYSTEM)) {
            gSystem[gSystemCount++] = gItem;
        }
    }
    pthread_mutex_unlock(&gLock);
    atomic_fetch_add(&gListSerial, 1);
}

static void list_task(uint8_t task) {
    if ((task == kHakenTaskUserBegin) || (task == kHakenTaskSysBegin)) {
        pthread_mutex_lock(&gLock);

        if (task == kHakenTaskUserBegin) {
            gUserCount = 0;
        } else {
            gSystemCount = 0;
        }
        pthread_mutex_unlock(&gLock);
        atomic_store(&gListing, (task == kHakenTaskUserBegin) ? 1 : 2);
    } else if ((task == kHakenTaskUserEnd) || (task == kHakenTaskSysEnd)) {
        atomic_store(&gListing, 0);
        atomic_fetch_add(&gListSerial, 1);
    }
}

// notes §21: what may also come by itself goes straight into the edit buffer we show
static tHakenBytes * bytes_of_stream(tHakenPreset * p) {
    switch (gStream) {
        case kHakenStreamGraph:
        case kHakenStreamGraph + 1:
        case kHakenStreamGraph + 2:
            return &p->graph[gStream - kHakenStreamGraph];

        case kHakenStreamKinetic:
            return &p->kinetic;

        case kHakenStreamBiqSin:
            return &p->biqSin;

        case kHakenStreamConv:
            return &p->conv;

        default:
            return NULL;
    }
}

static void keep_live_bytes(void) {
    if (bytes_of_stream(&gPreset) != NULL) {
        pthread_mutex_lock(&gLock);
        keep_bytes(bytes_of_stream(&gPreset));
        gPreset.liveSerial++;
        pthread_mutex_unlock(&gLock);
    }
}

// notes §13: what the configuration reply carries besides the matrix and Mat_Poke
static void keep_stream(void) {
    if (gStream == kHakenStreamFloat) {
        keep_float();
        return;
    }

    if (atomic_load(&gListing) != 0) {
        keep_listed();
        return;
    }
    keep_live_bytes();

    switch (gStream) {
        case kHakenStreamText:
        {
            // notes §21: the first of a reply; what it leaves out is not the sound before's
            memset(gReading.graph, 0, sizeof(gReading.graph));
            memset(&gReading.kinetic, 0, sizeof(gReading.kinetic));
            memset(&gReading.biqSin, 0, sizeof(gReading.biqSin));
            memset(&gReading.conv, 0, sizeof(gReading.conv));

            uint32_t o = 0;

            for (uint32_t i = 0; (i < gStreamLength) && ((o + 1) < sizeof(gReading.conText)); i++) {
                if (gStreamBytes[i] != 0) {
                    gReading.conText[o++] = (char)gStreamBytes[i];
                }
            }

            gReading.conText[o] = '\0';
            break;
        }

        case kHakenStreamGraph:
        case kHakenStreamGraph + 1:
        case kHakenStreamGraph + 2:
            keep_bytes(&gReading.graph[gStream - kHakenStreamGraph]);
            break;

        case kHakenStreamGraphT0:
        case kHakenStreamGraphT0 + 1:
            keep_bytes(&gReading.graphT[gStream - kHakenStreamGraphT0]);
            break;

        case kHakenStreamKinetic:
            keep_bytes(&gReading.kinetic);
            break;

        case kHakenStreamBiqSin:
            keep_bytes(&gReading.biqSin);
            break;

        case kHakenStreamConv:
            keep_bytes(&gReading.conv);
            break;

        case kHakenStreamThumb:
            memset(gReading.thumbKnown, 0, sizeof(gReading.thumbKnown));

            for (uint32_t i = 0; (i + 3) < gStreamLength; i += 4) {
                uint8_t f = gStreamBytes[i];

                if (f < (HAKEN_FORMULAS + 4)) {
                    memcpy(gReading.thumb[f], &gStreamBytes[i + 1], 3);
                    gReading.thumbKnown[f] = true;
                }
            }

            break;

        default:
            break;
    }
}

static void end_stream(void) {
    keep_stream();

    if (gStream == kHakenStreamMat) {
        for (uint32_t i = 0; (i + 1) < gStreamLength; i += 2) {
            gReading.matPoke[gStreamBytes[i] & 0x7F] = gStreamBytes[i + 1];
        }
    } else if ((gStream == kHakenStreamForm) && (gFormSel > 0) && (gFormSel < HAKEN_FORMULAS)) {   // notes §5
        pthread_mutex_lock(&gLock);

        for (uint32_t i = 0; (i + 1) < gStreamLength; i += 2) {
            gPreset.formula[gFormSel][gStreamBytes[i] & 0x7F] = gStreamBytes[i + 1];
        }

        gPreset.formulaRead[gFormSel] = true;
        gPreset.formulaSerial++;
        pthread_mutex_unlock(&gLock);
    }

    if ((gStream == kHakenStreamName) && gConfigOpen) {   // notes §16: not the names of a preset list
        char     name[HAKEN_NAME_MAX];

        gConfigOpen            = false;
        note_activity();
        uint32_t o = 0;

        for (uint32_t i = 0; (i < gStreamLength) && ((o + 1) < sizeof(name)); i++) {
            if (gStreamBytes[i] != 0) {
                name[o++] = (char)gStreamBytes[i];
            }
        }

        name[o]                = '\0';
        memcpy(gReading.name, name, sizeof(gReading.name));
        pthread_mutex_lock(&gLock);
        snprintf(gDevice.presetName, sizeof(gDevice.presetName), "%s", name);
        // notes §4: the Name stream ends a configuration reply
        gReading.serial        = gPreset.serial + 1;
        gReading.liveSerial    = gPreset.liveSerial;
        memcpy(gReading.formula, gPreset.formula, sizeof(gReading.formula));
        memset(gReading.formulaRead, 0, sizeof(gReading.formulaRead));
        gReading.formulaSerial = gPreset.formulaSerial;
        gPreset                = gReading;
        pthread_mutex_unlock(&gLock);
    }
    gStream       = -1;
    gStreamLength = 0;
}

static void matrix_cc(uint8_t cc, uint8_t value) {
    if (cc == kHakenCcMatOp) {
        if (value == kHakenMatClear) {   // notes §7: the instrument loaded another preset
            atomic_store(&gPresetChanged, true);
            keys_forgotten();
        } else if (value == kHakenMatStart) {
            gInMatrix   = true;
            gConfigOpen = true;
            atomic_store(&gListing, 0);   // a list whose end was lost
            note_activity();
            memset(gReading.matrix, 0, sizeof(gReading.matrix));
            memset(gReading.matDec, 0, sizeof(gReading.matDec));
        } else if (value == kHakenMatNoHilite) {
            gInMatrix = false;
        }
    } else if (cc == kHakenCcRow) {
        gRow = value;
    } else if (cc == kHakenCcCol) {
        gCol = value;
    } else if (cc == kHakenCcMatDecHi) {
        gDecHi = value;
        gDecLo = 0;
    } else if (cc == kHakenCcMatDecLo) {
        gDecLo = value;
    } else if ((cc == kHakenCcMatVal) && gInMatrix && (gRow < HAKEN_ROWS) && (gCol < HAKEN_COLUMNS)) {
        gReading.matrix[gRow][gCol] = value;
        gReading.matDec[gRow][gCol] = ((value & ~kHakenMatMuted) == kHakenMatDec) ? (uint16_t)((gDecHi * 100) + gDecLo) : 0;
        gDecHi                      = 0;
        gDecLo                      = 0;
    } else if (cc == kHakenCcFormSel) {
        gFormSel = value;
    }
}

static void ch16_cc(uint8_t cc, uint8_t value) {
    matrix_cc(cc, value);

    if (cc == kHakenCcBankH) {
        gItem.bankH = value;
    } else if (cc == kHakenCcBankL) {
        gItem.bankL = value;
    } else if (cc == kHakenCcTask) {
        list_task(value);
    }

    if (cc == kHakenCcStream) {
        end_stream();

        if (value != kHakenStreamEnd) {
            gStream = value;
        }
        return;
    }
    pthread_mutex_lock(&gLock);

    if (cc == kHakenCcVersHi) {
        gVersHi     = value;
        gHaveVersHi = true;
    } else if ((cc == kHakenCcVersLo) && gHaveVersHi) {
        gDevice.firmware = ((128.0 * gVersHi) + value) / 100.0;
    } else if ((cc == kHakenCcTask) && (value == kHakenTaskReducePoly)) {
        gDevice.reducePolyAt = seconds_now();
    } else if (cc == kHakenCcUsage) {     // notes §10: 32 x DSP + usage in 4% units
        if ((value >> 5) < 4) {
            gDevice.dspUsage[value >> 5] = (uint8_t)((value & 31) * 4);
        }
    } else if (cc == kHakenCcGrid) {
        gReading.grid = value;
        gPreset.grid  = value;
        gPreset.liveSerial++;
    } else if (cc == kHakenCcCvcHi) {
        snprintf(gDevice.hardware, sizeof(gDevice.hardware), "%s", hardware_name(value >> 2));
    }
    pthread_mutex_unlock(&gLock);
}

// notes §6: macros arrive as a low 7 bits (cc86, or cc97 for m49..m90) then the controller
static int macro_of(uint8_t cc) {
    if ((cc >= 12) && (cc <= 17)) {
        return cc - 11;
    }

    if ((cc >= 40) && (cc <= 63)) {
        return 7 + (cc - 40);
    }

    if ((cc >= 102) && (cc <= 119)) {
        return 31 + (cc - 102);
    }
    return 0;
}

static void ch1_cc(uint8_t cc, uint8_t value) {
    if (cc == kHakenCcFracPed) {
        gLowBits       = value;
        gLowIsExtended = false;
        return;
    }

    if (cc == kHakenCcFracPedEx) {
        gLowBits       = value;
        gLowIsExtended = true;
        return;
    }
    int macro = macro_of(cc);

    if ((macro > 0) && !gLowIsExtended) {
        int word = (value << 7) | gLowBits;

        gReading.macro[macro] = (macro <= 6) ? (word / (double)(127 << 7)) : ((word - 0x2000) / (double)0x2000);
    }
    gReading.ch1[cc] = value;
    pthread_mutex_lock(&gLock);   // notes §21
    gPreset.ch1[cc]  = value;

    if (macro > 0) {
        gPreset.macro[macro] = gReading.macro[macro];
    }
    gPreset.liveSerial++;
    pthread_mutex_unlock(&gLock);

    if (cc == CC_SUSTAIN) {
        gPedalDown = value > 0;
        note_activity();
    }
    gLowBits         = 0;
    gLowIsExtended   = false;
}

// notes §1
static void message(const uint8_t * m, uint32_t length) {
    uint8_t status  = m[0] & 0xF0;
    uint8_t channel = m[0] & 0x0F;

    if ((channel == kHakenCh16) && (status == 0xA0) && (length == 3)) {
        if ((gStream >= 0) && ((gStreamLength + 2) <= STREAM_MAX)) {
            gStreamBytes[gStreamLength++] = m[1];
            gStreamBytes[gStreamLength++] = m[2];
        }
        return;
    }

    if ((channel == kHakenCh16) && (status == 0xD0) && (length == 2)) {
        if ((gStream >= 0) && (gStreamLength < STREAM_MAX)) {
            gStreamBytes[gStreamLength++] = m[1];
        }
        return;
    }
    end_stream();   // notes §1: the instrument does not always close a stream

    if ((channel != kHakenCh16) && ((status == 0x90) || (status == 0x80)) && (length == 3)) {
        key(channel, m[1], (status == 0x90) && (m[2] > 0));
    }

    if ((channel != kHakenCh16) && (status == 0xB0) && ((m[1] == CC_ALL_SOUND_OFF) || (m[1] == CC_ALL_NOTES_OFF))) {
        keys_up();   // on every channel, whichever it names; a key still held is then started again
    }

    if ((channel != kHakenCh16) && (status == 0xD0) && (m[1] > 0)) {   // a key already down when we connected
        note_activity();
    }

    if ((channel == kHakenCh1) && (status == 0xB0) && (length == 3)) {
        ch1_cc(m[1], m[2]);
    }

    if ((channel == kHakenCh16) && (status == 0xB0) && (length == 3)) {
        ch16_cc(m[1], m[2]);
    }

    if ((channel == kHakenCh16) && (status == 0xC0) && (atomic_load(&gListing) != 0)) {
        list_item_done(m[1]);
    }
}

static uint32_t message_length(uint8_t status) {
    switch (status & 0xF0) {
        case 0xC0:
        case 0xD0:
            return 2;

        default:
            return 3;
    }
}

// notes §15: bytes as MIDI defines them - real-time bytes anywhere, a status byte ends what it interrupts, a message
// may run on into the next packet - so a message never takes a status byte as data
static uint32_t parse_bytes(const uint8_t * data, uint32_t length) {
    static uint8_t  running;
    static uint8_t  m[3];
    static uint32_t have;
    static bool     inSysEx;
    uint32_t        count = 0;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t b = data[i];

        if (b >= 0xF8) {                // real-time: clock, start, stop, active sensing ...
            continue;
        }

        if (b == 0xF0) {
            inSysEx = true;
            running = 0;
            continue;
        }

        if (b >= 0xF1) {                // system common (0xF7 ends a SysEx): no running status after it
            inSysEx = false;
            running = 0;
            continue;
        }

        if (b & 0x80) {
            inSysEx = false;
            running = b;
            have    = 0;
            continue;
        }

        if (inSysEx || (running == 0)) {
            continue;
        }
        m[0]        = running;
        m[1 + have] = b;
        have++;

        if ((1 + have) == message_length(running)) {
            message(m, 1 + have);
            have = 0;
            count++;
        }
    }

    return count;
}

#if defined (_WIN32)

// notes §17: what CoreMIDI does on the Mac, on winmm - the ports by name, the input callback, and a thread that
// sends each message at its time
static void received(const uint8_t * bytes, uint32_t length) {
    uint32_t count = parse_bytes(bytes, length);

    pthread_mutex_lock(&gLock);
    gDevice.heard     = true;
    gDevice.received += count;
    pthread_mutex_unlock(&gLock);

    if (gWake != NULL) {
        gWake();
    }
}

static void CALLBACK in_proc(HMIDIIN in, UINT message, DWORD_PTR instance, DWORD_PTR param1, DWORD_PTR param2) {
    (void)in;
    (void)instance;
    (void)param2;

    if (message == MIM_DATA) {
        uint8_t bytes[3] = {(uint8_t)(param1 & 0xFF), (uint8_t)((param1 >> 8) & 0xFF), (uint8_t)((param1 >> 16) & 0xFF)};

        received(bytes, (bytes[0] >= 0xF8) ? 1 : message_length(bytes[0]));
    }
}

static const char * strcasestr(const char * text, const char * wanted) {
    size_t n = strlen(wanted);

    for ( ; *text != '\0'; text++) {
        if (_strnicmp(text, wanted, n) == 0) {
            return text;
        }
    }

    return (n == 0) ? text : NULL;
}

static void port_name(bool input, UINT index, char * out, size_t size) {
    out[0] = '\0';

    if (input) {
        MIDIINCAPSA caps;

        if (midiInGetDevCapsA(index, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            snprintf(out, size, "%s", caps.szPname);
        }
    } else {
        MIDIOUTCAPSA caps;

        if (midiOutGetDevCapsA(index, &caps, sizeof(caps)) == MMSYSERR_NOERROR) {
            snprintf(out, size, "%s", caps.szPname);
        }
    }
}

// notes §17: "MIDIIN5 (name)" / "MIDIOUT5 (name)" become "5 (name)" - the port number stays
static void without_direction(const char * name, char * out, size_t size) {
    if ((strncmp(name, "MIDIIN", 6) == 0) && (strchr(name, '(') != NULL)) {
        snprintf(out, size, "%s", name + 6);
    } else if ((strncmp(name, "MIDIOUT", 7) == 0) && (strchr(name, '(') != NULL)) {
        snprintf(out, size, "%s", name + 7);
    } else {
        snprintf(out, size, "%s", name);
    }
}

static int find(bool input, const char * wanted) {
    char name[HAKEN_PORT_MAX];
    char core[HAKEN_PORT_MAX];
    char wantedCore[HAKEN_PORT_MAX];
    UINT count = input ? midiInGetNumDevs() : midiOutGetNumDevs();

    without_direction(wanted, wantedCore, sizeof(wantedCore));

    for (int pass = 0; pass < 2; pass++) {   // a whole name first: "Osmose" is part of "(Osmose)", port 2's
        for (UINT i = 0; i < count; i++) {
            port_name(input, i, name, sizeof(name));
            without_direction(name, core, sizeof(core));

            if ((pass == 0) ? (_stricmp(core, wantedCore) == 0) : (strcasestr(core, wantedCore) != NULL)) {
                return (int)i;
            }
        }
    }

    return -1;
}

#define OUT_QUEUE    (1 << 16)

typedef struct {
    uint64_t at;
    DWORD    message;
} tQueued;

static tQueued         gQueue[OUT_QUEUE];
static uint32_t        gQueueHead, gQueueTail;
static pthread_mutex_t gQueueLock = PTHREAD_MUTEX_INITIALIZER;

static uint64_t mach_absolute_time(void) {
    LARGE_INTEGER now;

    QueryPerformanceCounter(&now);
    return (uint64_t)now.QuadPart;
}

static void * sender(void * unused) {
    (void)unused;

    for ( ; ;) {
        uint64_t now = mach_absolute_time();

        pthread_mutex_lock(&gQueueLock);

        while ((gQueueHead != gQueueTail) && (gQueue[gQueueHead].at <= now)) {
            if (gDest != NULL) {
                midiOutShortMsg(gDest, gQueue[gQueueHead].message);
            }
            gQueueHead = (gQueueHead + 1) % OUT_QUEUE;
        }
        pthread_mutex_unlock(&gQueueLock);
        Sleep(1);
    }

    return NULL;
}

static bool queue_message(const uint8_t * bytes, uint64_t at) {
    bool queued = false;

    pthread_mutex_lock(&gQueueLock);

    if (((gQueueTail + 1) % OUT_QUEUE) != gQueueHead) {
        gQueue[gQueueTail] = (tQueued){
            at, (DWORD)bytes[0] | ((DWORD)bytes[1] << 8) | ((DWORD)bytes[2] << 16)
        };
        gQueueTail         = (gQueueTail + 1) % OUT_QUEUE;
        queued             = true;
    }
    pthread_mutex_unlock(&gQueueLock);
    return queued;
}

static void queue_clear(void) {
    pthread_mutex_lock(&gQueueLock);
    gQueueHead = gQueueTail;
    pthread_mutex_unlock(&gQueueLock);
}

void haken_midi_init(void ( *wake )(void)) {
    pthread_t thread;

    gWake = wake;
    timeBeginPeriod(1);
    pthread_create(&thread, NULL, sender, NULL);
    pthread_detach(thread);
}

void haken_midi_disconnect(void) {
    queue_clear();
    pthread_mutex_lock(&gQueueLock);

    if (gSource != NULL) {
        midiInStop(gSource);
        midiInReset(gSource);
        midiInClose(gSource);
    }

    if (gDest != NULL) {
        midiOutReset(gDest);
        midiOutClose(gDest);
    }
    gSource = NULL;
    gDest   = NULL;
    pthread_mutex_unlock(&gQueueLock);

    pthread_mutex_lock(&gLock);
    keys_forgotten();
    gDevice = (tHakenDevice){
        0
    };
    pthread_mutex_unlock(&gLock);
}

// notes §2, §17
bool haken_midi_connect(const char * portName) {
    // notes §17: winmm does not name the Osmose's haken port; it is the fifth, "MIDIIN5 (Osmose 49)"
    static const char *const kDefaults[]           = {"haken", "EaganMatrix", "Continuum", "5 (Osmose"};
    char                     found[HAKEN_PORT_MAX] = {0};
    int                      source                = -1;
    int                      dest                  = -1;
    HMIDIIN                  in                    = NULL;
    HMIDIOUT                 out                   = NULL;

    haken_midi_disconnect();

    if (portName != NULL) {
        source = find(true, portName);
        dest   = find(false, portName);
    }

    for (size_t i = 0; (portName == NULL) && (source < 0) && (i < (sizeof(kDefaults) / sizeof(kDefaults[0]))); i++) {
        source = find(true, kDefaults[i]);
        dest   = find(false, kDefaults[i]);
    }

    if ((source < 0) || (dest < 0)) {
        return false;
    }

    if (midiOutOpen(&out, (UINT)dest, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return false;
    }

    if (midiInOpen(&in, (UINT)source, (DWORD_PTR)in_proc, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
        midiOutClose(out);
        return false;
    }
    midiInStart(in);
    port_name(false, (UINT)dest, found, sizeof(found));

    pthread_mutex_lock(&gQueueLock);
    gSource           = in;
    gDest             = out;
    pthread_mutex_unlock(&gQueueLock);

    pthread_mutex_lock(&gLock);
    gDevice.connected = true;
    snprintf(gDevice.port, sizeof(gDevice.port), "%s", found);
    pthread_mutex_unlock(&gLock);

    haken_midi_request_config();
    return true;
}

// notes §19
bool haken_midi_port_present(void) {
    tHakenDevice d = haken_midi_device();

    return d.connected && (find(true, d.port) >= 0) && (find(false, d.port) >= 0);
}

uint32_t haken_midi_port_names(char names[][HAKEN_PORT_MAX], uint32_t max) {
    uint32_t n = 0;

    for (UINT i = 0; (i < midiOutGetNumDevs()) && (n < max); i++) {
        port_name(false, i, names[n], HAKEN_PORT_MAX);

        if (find(true, names[n]) >= 0) {   // a port both ways
            n++;
        }
    }

    return n;
}

#elif defined (__linux__)

// notes §18: what CoreMIDI does on the Mac, on the ALSA sequencer - the ports by name, a thread that reads, and one
// that sends each message at its time, as the Windows version's
#define OUT_QUEUE    (1 << 16)

typedef struct {
    uint64_t at;
    uint8_t  bytes[3];
} tQueued;

static tQueued         gQueue[OUT_QUEUE];
static uint32_t        gQueueHead, gQueueTail;
static pthread_mutex_t gQueueLock = PTHREAD_MUTEX_INITIALIZER;

static void received(const uint8_t * bytes, uint32_t length) {
    uint32_t count = parse_bytes(bytes, length);

    pthread_mutex_lock(&gLock);
    gDevice.heard     = true;
    gDevice.received += count;
    pthread_mutex_unlock(&gLock);

    if (gWake != NULL) {
        gWake();
    }
}

static void * reader(void * unused) {
    snd_midi_event_t * decoder = NULL;

    (void)unused;

    if (snd_midi_event_new(STREAM_MAX, &decoder) < 0) {
        return NULL;
    }
    snd_midi_event_no_status(decoder, 1);   // every message whole: parse_bytes() is given no running status

    for ( ; ;) {
        snd_seq_event_t * ev    = NULL;
        uint8_t           bytes[16];
        long              length;
        int               error = snd_seq_event_input(gSeqIn, &ev);
        bool              ours;

        if ((error < 0) || (ev == NULL)) {
            if ((error != -EAGAIN) && (error != -ENOSPC)) {   // the sequencer gone, say: not a busy loop
                const struct timespec nap = {0, 10000000};

                nanosleep(&nap, NULL);
            }
            continue;
        }
        pthread_mutex_lock(&gQueueLock);   // connect and disconnect change the source under it
        ours   = gSource && (ev->source.client == gSourceAddr.client) && (ev->source.port == gSourceAddr.port);
        pthread_mutex_unlock(&gQueueLock);

        if (!ours) {
            continue;
        }
        length = snd_midi_event_decode(decoder, bytes, sizeof(bytes), ev);

        if (length > 0) {
            received(bytes, (uint32_t)length);
        }
    }

    return NULL;
}

// "Client:Port", or the port's name alone when it already begins with the client's
static void port_name(const snd_seq_client_info_t * client, const snd_seq_port_info_t * port, char * out,
                      size_t size) {
    const char * clientName = snd_seq_client_info_get_name((snd_seq_client_info_t *)client);
    const char * portName   = snd_seq_port_info_get_name(port);

    if (strncmp(portName, clientName, strlen(clientName)) == 0) {
        snprintf(out, size, "%s", portName);
    } else {
        snprintf(out, size, "%s:%s", clientName, portName);
    }
}

// The ports another program can be connected to, one way: callback for each until it says stop
static bool each_port(bool input, bool (*visit)(const char * name, snd_seq_addr_t addr, void * context),
                      void * context) {
    snd_seq_client_info_t * client;
    snd_seq_port_info_t *   port;
    unsigned int            wanted = input ? (SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ) :
                                     (SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE);
    char                    name[HAKEN_PORT_MAX];

    if (gSeqOut == NULL) {
        return false;
    }
    snd_seq_client_info_alloca(&client);
    snd_seq_port_info_alloca(&port);
    snd_seq_client_info_set_client(client, -1);

    while (snd_seq_query_next_client(gSeqOut, client) >= 0) {
        int id = snd_seq_client_info_get_client(client);

        if ((id == SND_SEQ_CLIENT_SYSTEM) || (id == snd_seq_client_id(gSeqIn)) || (id == snd_seq_client_id(gSeqOut))) {
            continue;
        }
        snd_seq_port_info_set_client(port, id);
        snd_seq_port_info_set_port(port, -1);

        while (snd_seq_query_next_port(gSeqOut, port) >= 0) {
            if ((snd_seq_port_info_get_capability(port) & wanted) != wanted) {
                continue;
            }
            port_name(client, port, name, sizeof(name));

            if (visit(name, *snd_seq_port_info_get_addr(port), context)) {
                return true;
            }
        }
    }
    return false;
}

typedef struct {
    const char *   wanted;
    bool           whole;   // the whole name, or a part of it
    snd_seq_addr_t found;
} tFind;

static bool find_visit(const char * name, snd_seq_addr_t addr, void * context) {
    tFind * f = context;

    if (f->whole ? (strcasecmp(name, f->wanted) == 0) : (strcasestr(name, f->wanted) != NULL)) {
        f->found = addr;
        return true;
    }
    return false;
}

static bool find(bool input, const char * wanted, snd_seq_addr_t * out) {
    for (int pass = 0; pass < 2; pass++) {   // a whole name first, as on Windows (notes §17)
        tFind f = {
            wanted, pass == 0, {0, 0}
        };

        if (each_port(input, find_visit, &f)) {
            if (out != NULL) {
                *out = f.found;
            }
            return true;
        }
    }

    return false;
}

static bool name_of(bool input, snd_seq_addr_t addr, char * out, size_t size);

// The Mac's name for the clock the counts and times are kept on (notes §11): here CLOCK_MONOTONIC in nanoseconds
static uint64_t mach_absolute_time(void) {
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    return ((uint64_t)now.tv_sec * 1000000000u) + (uint64_t)now.tv_nsec;
}

static void * sender(void * unused) {
    snd_midi_event_t *    encoder = NULL;
    const struct timespec nap     = {0, 250000};   // notes §18: a quarter of a millisecond

    (void)unused;

    if (snd_midi_event_new(16, &encoder) < 0) {
        return NULL;
    }

    for ( ; ;) {
        uint64_t now  = mach_absolute_time();
        bool     sent = false;

        pthread_mutex_lock(&gQueueLock);

        while ((gQueueHead != gQueueTail) && (gQueue[gQueueHead].at <= now)) {
            snd_seq_event_t ev;

            snd_seq_ev_clear(&ev);
            snd_midi_event_reset_encode(encoder);

            if (  gDest && (snd_midi_event_encode(encoder, gQueue[gQueueHead].bytes, message_length(gQueue[gQueueHead].bytes[0]), &ev) > 0)
               && (ev.type != SND_SEQ_EVENT_NONE)) {
                snd_seq_ev_set_source(&ev, gOutPort);
                snd_seq_ev_set_subs(&ev);
                snd_seq_ev_set_direct(&ev);
                snd_seq_event_output(gSeqOut, &ev);
                sent = true;
            }
            gQueueHead = (gQueueHead + 1) % OUT_QUEUE;
        }

        if (sent) {
            snd_seq_drain_output(gSeqOut);
        }
        pthread_mutex_unlock(&gQueueLock);
        nanosleep(&nap, NULL);
    }

    return NULL;
}

static bool queue_message(const uint8_t * bytes, uint64_t at) {
    bool queued = false;

    pthread_mutex_lock(&gQueueLock);

    if (((gQueueTail + 1) % OUT_QUEUE) != gQueueHead) {
        gQueue[gQueueTail] = (tQueued){
            at, {
                bytes[0], bytes[1], bytes[2]
            }
        };
        gQueueTail         = (gQueueTail + 1) % OUT_QUEUE;
        queued             = true;
    }
    pthread_mutex_unlock(&gQueueLock);
    return queued;
}

static void queue_clear(void) {
    pthread_mutex_lock(&gQueueLock);
    gQueueHead = gQueueTail;
    pthread_mutex_unlock(&gQueueLock);
}

void haken_midi_init(void ( *wake )(void)) {
    pthread_t thread;

    gWake    = wake;

    if (  (snd_seq_open(&gSeqIn, "default", SND_SEQ_OPEN_INPUT, 0) < 0)
       || (snd_seq_open(&gSeqOut, "default", SND_SEQ_OPEN_OUTPUT, 0) < 0)) {
        fprintf(stderr, "Osmoser: no ALSA sequencer - MIDI is off\n");
        gSeqIn  = NULL;
        gSeqOut = NULL;
        return;
    }
    snd_seq_set_client_name(gSeqIn, "Osmoser");
    snd_seq_set_client_name(gSeqOut, "Osmoser");
    gInPort  = snd_seq_create_simple_port(gSeqIn, "in", SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,
                                          SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    gOutPort = snd_seq_create_simple_port(gSeqOut, "out", SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ,
                                          SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    pthread_create(&thread, NULL, reader, NULL);
    pthread_detach(thread);
    pthread_create(&thread, NULL, sender, NULL);
    pthread_detach(thread);
}

void haken_midi_disconnect(void) {
    queue_clear();
    pthread_mutex_lock(&gQueueLock);

    if (gSource) {
        snd_seq_disconnect_from(gSeqIn, gInPort, gSourceAddr.client, gSourceAddr.port);
    }

    if (gDest) {
        snd_seq_disconnect_to(gSeqOut, gOutPort, gDestAddr.client, gDestAddr.port);
    }
    gSource = false;
    gDest   = false;
    pthread_mutex_unlock(&gQueueLock);

    pthread_mutex_lock(&gLock);
    keys_forgotten();
    gDevice = (tHakenDevice){
        0
    };
    pthread_mutex_unlock(&gLock);
}

// notes §2, §18
bool haken_midi_connect(const char * portName) {
    static const char *const kDefaults[]           = {"haken", "EaganMatrix", "Continuum"};
    char                     found[HAKEN_PORT_MAX] = {0};
    snd_seq_addr_t           source                = {0, 0};
    snd_seq_addr_t           dest                  = {0, 0};
    bool                     haveSource            = false;
    bool                     haveDest              = false;

    haken_midi_disconnect();

    if (gSeqOut == NULL) {
        return false;
    }

    if (portName != NULL) {
        haveSource = find(true, portName, &source);
        haveDest   = find(false, portName, &dest);
    }

    for (size_t i = 0; (portName == NULL) && !haveSource && (i < (sizeof(kDefaults) / sizeof(kDefaults[0]))); i++) {
        haveSource = find(true, kDefaults[i], &source);
        haveDest   = find(false, kDefaults[i], &dest);
    }

    if (!haveSource || !haveDest) {
        return false;
    }

    if (snd_seq_connect_to(gSeqOut, gOutPort, dest.client, dest.port) < 0) {
        return false;
    }

    if (snd_seq_connect_from(gSeqIn, gInPort, source.client, source.port) < 0) {
        snd_seq_disconnect_to(gSeqOut, gOutPort, dest.client, dest.port);
        return false;
    }
    name_of(false, dest, found, sizeof(found));

    pthread_mutex_lock(&gQueueLock);
    gSourceAddr       = source;
    gDestAddr         = dest;
    gSource           = true;
    gDest             = true;
    pthread_mutex_unlock(&gQueueLock);

    pthread_mutex_lock(&gLock);
    gDevice.connected = true;
    snprintf(gDevice.port, sizeof(gDevice.port), "%s", found);
    pthread_mutex_unlock(&gLock);

    haken_midi_request_config();
    return true;
}

typedef struct {
    snd_seq_addr_t addr;
    char *         out;
    size_t         size;
} tNameOf;

static bool name_of_visit(const char * name, snd_seq_addr_t addr, void * context) {
    tNameOf * n = context;

    if ((addr.client == n->addr.client) && (addr.port == n->addr.port)) {
        snprintf(n->out, n->size, "%s", name);
        return true;
    }
    return false;
}

static bool name_of(bool input, snd_seq_addr_t addr, char * out, size_t size) {
    tNameOf n = {
        addr, out, size
    };

    out[0] = '\0';
    return each_port(input, name_of_visit, &n);
}

typedef struct {
    char (*names)[HAKEN_PORT_MAX];
    uint32_t max;
    uint32_t n;
} tNames;

static bool names_visit(const char * name, snd_seq_addr_t addr, void * context) {
    tNames * l = context;

    (void)addr;

    if (find(true, name, NULL)) {   // a port both ways
        snprintf(l->names[l->n], HAKEN_PORT_MAX, "%s", name);
        l->n++;
    }
    return l->n >= l->max;
}

// notes §19
bool haken_midi_port_present(void) {
    tHakenDevice d = haken_midi_device();

    return d.connected && find(true, d.port, NULL) && find(false, d.port, NULL);
}

uint32_t haken_midi_port_names(char names[][HAKEN_PORT_MAX], uint32_t max) {
    tNames l = {
        names, max, 0
    };

    if (max > 0) {
        each_port(false, names_visit, &l);
    }
    return l.n;
}

#else

static void read_proc(const MIDIPacketList * list, void * readRef, void * srcRef) {
    (void)readRef;
    (void)srcRef;
    const MIDIPacket * packet = &list->packet[0];
    uint32_t           count  = 0;

    for (UInt32 p = 0; p < list->numPackets; p++) {
        count += parse_bytes(packet->data, packet->length);
        packet = MIDIPacketNext(packet);
    }

    pthread_mutex_lock(&gLock);
    gDevice.heard     = true;
    gDevice.received += count;
    pthread_mutex_unlock(&gLock);

    if (gWake != NULL) {
        gWake();
    }
}

static void endpoint_name(MIDIEndpointRef endpoint, char * out, size_t size) {
    CFStringRef name = NULL;

    out[0] = '\0';

    if ((MIDIObjectGetStringProperty(endpoint, kMIDIPropertyDisplayName, &name) == noErr) && (name != NULL)) {
        CFStringGetCString(name, out, (CFIndex)size, kCFStringEncodingUTF8);
        CFRelease(name);
    }
}

static MIDIEndpointRef find(bool source, const char * wanted) {
    char      name[HAKEN_PORT_MAX];
    ItemCount count = source ? MIDIGetNumberOfSources() : MIDIGetNumberOfDestinations();

    for (ItemCount i = 0; i < count; i++) {
        MIDIEndpointRef endpoint = source ? MIDIGetSource(i) : MIDIGetDestination(i);

        endpoint_name(endpoint, name, sizeof(name));

        if (strcasestr(name, wanted) != NULL) {
            return endpoint;
        }
    }

    return 0;
}

static bool listed(bool source, MIDIEndpointRef wanted) {
    ItemCount count = source ? MIDIGetNumberOfSources() : MIDIGetNumberOfDestinations();

    for (ItemCount i = 0; i < count; i++) {
        if ((source ? MIDIGetSource(i) : MIDIGetDestination(i)) == wanted) {
            return true;
        }
    }

    return false;
}

void haken_midi_init(void ( *wake )(void)) {
    gWake = wake;
    MIDIClientCreate(CFSTR("Osmoser"), NULL, NULL, &gClient);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    MIDIInputPortCreate(gClient, CFSTR("in"), read_proc, NULL, &gInPort);
#pragma clang diagnostic pop
    MIDIOutputPortCreate(gClient, CFSTR("out"), &gOutPort);
}

void haken_midi_disconnect(void) {
    if (gSource != 0) {
        MIDIPortDisconnectSource(gInPort, gSource);
    }
    gSource = 0;
    gDest   = 0;
    pthread_mutex_lock(&gLock);
    keys_forgotten();
    gDevice = (tHakenDevice){
        0
    };
    pthread_mutex_unlock(&gLock);
}

// notes §2
bool haken_midi_connect(const char * portName) {
    static const char *const kDefaults[]           = {"haken", "EaganMatrix", "Continuum"};
    char                     found[HAKEN_PORT_MAX] = {0};
    MIDIEndpointRef          source                = 0;
    MIDIEndpointRef          dest                  = 0;

    haken_midi_disconnect();

    if (portName != NULL) {
        source = find(true, portName);
        dest   = find(false, portName);
    }

    for (size_t i = 0; (portName == NULL) && (source == 0) && (i < (sizeof(kDefaults) / sizeof(kDefaults[0]))); i++) {
        source = find(true, kDefaults[i]);
        dest   = find(false, kDefaults[i]);
    }

    if ((source == 0) || (dest == 0)) {
        return false;
    }
    endpoint_name(source, found, sizeof(found));
    MIDIPortConnectSource(gInPort, source, NULL);
    gSource           = source;
    gDest             = dest;

    pthread_mutex_lock(&gLock);
    gDevice.connected = true;
    snprintf(gDevice.port, sizeof(gDevice.port), "%s", found);
    pthread_mutex_unlock(&gLock);

    haken_midi_request_config();
    return true;
}

// notes §19
bool haken_midi_port_present(void) {
    tHakenDevice d = haken_midi_device();

    return d.connected && listed(true, gSource) && listed(false, gDest);
}

uint32_t haken_midi_port_names(char names[][HAKEN_PORT_MAX], uint32_t max) {
    uint32_t n = 0;

    for (ItemCount i = 0; (i < MIDIGetNumberOfDestinations()) && (n < max); i++) {
        endpoint_name(MIDIGetDestination(i), names[n], HAKEN_PORT_MAX);

        if (find(true, names[n]) != 0) {   // a port both ways
            n++;
        }
    }

    return n;
}

#endif

// notes §3: OSMOSER_SEND_GAP_MS overrides the pace, a test aid
static double send_gap_ms(void) {
    static double gap = 0.0;

    if (gap == 0.0) {
        const char * text = getenv("OSMOSER_SEND_GAP_MS");

        gap = ((text != NULL) && (atof(text) >= 0.2)) ? atof(text) : 0.8;
    }
    return gap;
}

// notes §3: one message every SEND_GAP_MS, scheduled by timestamp so nothing waits here, and in order
static uint64_t     gNextSendAt; // host time the next message may go

// notes §11: each send's start and size, so the messages already gone can be counted
#define SEND_SEGMENTS    (1024)

typedef struct {
    uint64_t start;            // host time of its first message
    uint32_t count;
    uint64_t before;           // messages scheduled before it
} tSendSegment;

static tSendSegment gSegments[SEND_SEGMENTS];
static uint32_t     gSegmentNext;
static uint64_t     gScheduled;

#if defined (_WIN32)

static uint64_t host_ticks(double ms) {
    static LARGE_INTEGER frequency;

    if (frequency.QuadPart == 0) {
        QueryPerformanceFrequency(&frequency);
    }
    return (uint64_t)(ms * (double)frequency.QuadPart / 1000.0);
}

#elif defined (__linux__)

static uint64_t host_ticks(double ms) {
    return (uint64_t)(ms * 1e6);
}

#else

static uint64_t host_ticks(double ms) {
    static mach_timebase_info_data_t tb;

    if (tb.denom == 0) {
        mach_timebase_info(&tb);
    }
    return (uint64_t)((ms * 1e6) * tb.denom / tb.numer);
}

#endif

// notes §14: OSMOSER_DUMP_SENDS=<path> - a test aid, every message and pause written out, to compare two builds
static void dump_send(const tHakenMessage * m, double pauseMs) {
    static FILE * f;
    const char *  path = getenv("OSMOSER_DUMP_SENDS");

    if (path == NULL) {
        return;
    }

    if (f == NULL) {
        f = fopen(path, "w");
    }

    if (f == NULL) {
        return;
    }

    if (m == NULL) {
        fprintf(f, "pause %.0f\n", pauseMs);
    } else {
        for (uint32_t i = 0; (i + 2) < m->length; i += 3) {
            fprintf(f, "%02X %02X %02X\n", m->bytes[i], m->bytes[i + 1], m->bytes[i + 2]);
        }
    }
    fflush(f);
}

bool haken_midi_send(const tHakenMessage * m) {
#if !defined (_WIN32) && !defined (__linux__)
    Byte     buffer[1024];
#endif
    uint32_t sent = 0;
    uint64_t now  = mach_absolute_time();
    uint64_t gap  = host_ticks(SEND_GAP_MS);

    if ((gDest == 0) || (m->length == 0)) {
        return false;
    }
    dump_send(m, 0.0);

    if (gNextSendAt < now) {
        gNextSendAt = now;
    }
    gSegments[gSegmentNext] = (tSendSegment){
        gNextSendAt, m->length / 3, gScheduled
    };
    gSegmentNext            = (gSegmentNext + 1) % SEND_SEGMENTS;
    gScheduled             += m->length / 3;

#if defined (_WIN32) || defined (__linux__)
    for ( ; sent < m->length; sent += 3) {   // notes §17, §18
        queue_message(&m->bytes[sent], gNextSendAt);
        gNextSendAt += gap;
    }
#else
    while (sent < m->length) {
        MIDIPacketList * list   = (MIDIPacketList *)buffer;
        MIDIPacket *     packet = MIDIPacketListInit(list);

        for (uint32_t k = 0; (k < SEND_PER_LIST) && (sent < m->length) && (packet != NULL); k++) {
            packet       = MIDIPacketListAdd(list, sizeof(buffer), packet, gNextSendAt, message_length(m->bytes[sent]), &m->bytes[sent]);
            sent        += 3;
            gNextSendAt += gap;
        }

        MIDISend(gOutPort, gDest, list);
    }
#endif
    return true;
}

// notes §9: nothing goes out for this long after what was sent last
void haken_midi_pause(double ms) {
    uint64_t now = mach_absolute_time();

    dump_send(NULL, ms);

    if (gNextSendAt < now) {
        gNextSendAt = now;
    }
    gNextSendAt += host_ticks(ms);
}

uint64_t haken_midi_scheduled(void) {
    return gScheduled;
}

// notes §11
uint64_t haken_midi_sent(void) {
    uint64_t now = mach_absolute_time();
    uint64_t gap = host_ticks(SEND_GAP_MS);

    for (uint32_t k = 1; k <= SEND_SEGMENTS; k++) {
        const tSendSegment * s = &gSegments[(gSegmentNext + SEND_SEGMENTS - k) % SEND_SEGMENTS];

        if (s->count == 0) {
            return s->before;
        }

        if (now >= s->start) {
            uint64_t gone = ((now - s->start) / gap) + 1;

            return s->before + ((gone < s->count) ? gone : s->count);
        }

        if (k == SEND_SEGMENTS) {
            return s->before;
        }
    }

    return gScheduled;
}

// notes §12: drop everything still queued; the count of what was sent stays true
void haken_midi_flush(void) {
    uint64_t sent = haken_midi_sent();

#if defined (_WIN32) || defined (__linux__)
    queue_clear();
#else
    if (gDest != 0) {
        MIDIFlushOutput(gDest);
    }
#endif
    memset(gSegments, 0, sizeof(gSegments));
    gSegments[0] = (tSendSegment){
        0, 0, sent
    };
    gSegmentNext = 1;
    gScheduled   = sent;
    gNextSendAt  = mach_absolute_time();
}

double haken_midi_queue_seconds(void) {
    uint64_t now = mach_absolute_time();

    return (gNextSendAt > now) ? ((double)(gNextSendAt - now) / (double)host_ticks(1000.0)) : 0.0;
}

bool haken_midi_preset_changed(void) {
    return atomic_exchange(&gPresetChanged, false);
}

// notes §8: what the Haken Editor sends every second; it alternates its value
void haken_midi_keepalive(void) {
    static bool   odd;
    tHakenMessage m;

    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcEditor, odd ? 85 : 42);
    haken_midi_send(&m);
    odd = !odd;
}

void haken_midi_request_config(void) {
    tHakenMessage m;

    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcTask, kHakenTaskConfig);
    haken_midi_send(&m);
}

// notes §21
void haken_midi_request_properties(void) {
    tHakenMessage m;

    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcMatOp, kHakenMatSendArrays);
    haken_midi_send(&m);
}

// notes §22
void haken_midi_request_list(bool system) {
    tHakenMessage m;

    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcTask, system ? kHakenTaskSysNames : kHakenTaskUserNames);
    haken_midi_send(&m);
}

uint32_t haken_midi_list(bool system, tHakenListed * out, uint32_t max) {
    uint32_t count;

    pthread_mutex_lock(&gLock);
    count = system ? gSystemCount : gUserCount;
    count = (count < max) ? count : max;
    memcpy(out, system ? gSystem : gUser, count * sizeof(*out));
    pthread_mutex_unlock(&gLock);
    return count;
}

uint32_t haken_midi_list_serial(void) {
    return atomic_load(&gListSerial);
}

bool haken_midi_listing(void) {
    return atomic_load(&gListing) != 0;
}

bool haken_midi_watched(double * value, double * age) {
    pthread_mutex_lock(&gLock);
    *value = gFloat;
    *age   = seconds_now() - gFloatAt;
    pthread_mutex_unlock(&gLock);
    return *age < 1.0;
}

void haken_midi_preset(tHakenPreset * out) {
    pthread_mutex_lock(&gLock);
    *out = gPreset;
    pthread_mutex_unlock(&gLock);
}

void haken_midi_request_formula(uint8_t formula) {
    tHakenMessage m;

    if (formula < HAKEN_FORMULAS) {     // read again: the copy held is no longer the latest
        pthread_mutex_lock(&gLock);
        gPreset.formulaRead[formula] = false;
        pthread_mutex_unlock(&gLock);
    }
    haken_message_clear(&m);
    haken_cc(&m, kHakenCh16, kHakenCcFormSel, formula);
    haken_midi_send(&m);
}

tHakenDevice haken_midi_device(void) {
    tHakenDevice copy;

    pthread_mutex_lock(&gLock);
    copy = gDevice;
    pthread_mutex_unlock(&gLock);
    return copy;
}
