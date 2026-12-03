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

#include <CoreMIDI/CoreMIDI.h>
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <strings.h>
#include <unistd.h>
#include <mach/mach_time.h>

#include "hakenMidi.h"

#define STREAM_MAX       (512)
#define SEND_GAP_MS      (1.1) // notes §3: the Haken Editor's own pace for firmware files
#define SEND_PER_LIST    (32)  // messages per packet list, each with its own time stamp

static MIDIClientRef   gClient;
static MIDIPortRef     gInPort;
static MIDIPortRef     gOutPort;
static MIDIEndpointRef gSource;
static MIDIEndpointRef gDest;
static void            (*gWake)(void);

static pthread_mutex_t gLock   = PTHREAD_MUTEX_INITIALIZER;
static tHakenDevice    gDevice;
static tHakenPreset    gPreset;    // under gLock

// receive-thread state for the preset being read
static tHakenPreset    gReading;
static bool            gInMatrix;
static uint8_t         gRow, gCol;
static uint8_t         gLowBits;
static bool            gLowIsExtended;   // cc97 (m49..m90) rather than cc86
static uint8_t         gFormSel;
static _Atomic bool    gPresetChanged;

// receive-thread state, touched only by read_proc
static int             gStream = -1;
static uint8_t         gStreamBytes[STREAM_MAX];
static uint32_t        gStreamLength;
static uint8_t         gVersHi;
static bool            gHaveVersHi;

static const char * hardware_name(uint8_t field) {
    static const char *const kNames[] = {
        "Unknown", "Continuum", "Continuum", "Continuum", "Continuum",          "ContinuuMini",
        "Osmose",  "Continuum", "Continuum", "Continuum", "EaganMatrix Module", "EaganMatrix Micro",
    };

    return (field < (sizeof(kNames) / sizeof(kNames[0]))) ? kNames[field] : "Unknown";
}

static void end_stream(void) {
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

    if (gStream == kHakenStreamName) {
        char     name[HAKEN_NAME_MAX];
        uint32_t o = 0;

        for (uint32_t i = 0; (i < gStreamLength) && ((o + 1) < sizeof(name)); i++) {
            if (gStreamBytes[i] != 0) {
                name[o++] = (char)gStreamBytes[i];
            }
        }

        name[o]                = '\0';
        pthread_mutex_lock(&gLock);
        snprintf(gDevice.presetName, sizeof(gDevice.presetName), "%s", name);
        // notes §4: the Name stream ends a configuration reply
        gReading.serial        = gPreset.serial + 1;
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
        } else if (value == kHakenMatStart) {
            gInMatrix = true;
            memset(gReading.matrix, 0, sizeof(gReading.matrix));
        } else if (value == kHakenMatNoHilite) {
            gInMatrix = false;
        }
    } else if (cc == kHakenCcRow) {
        gRow = value;
    } else if (cc == kHakenCcCol) {
        gCol = value;
    } else if ((cc == kHakenCcMatVal) && gInMatrix && (gRow < HAKEN_ROWS) && (gCol < HAKEN_COLUMNS)) {
        gReading.matrix[gRow][gCol] = value;
    } else if (cc == kHakenCcFormSel) {
        gFormSel = value;
    }
}

static void ch16_cc(uint8_t cc, uint8_t value) {
    matrix_cc(cc, value);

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
        struct timespec ts;

        clock_gettime(CLOCK_MONOTONIC, &ts);
        gDevice.reducePolyAt = (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
    } else if (cc == kHakenCcUsage) {     // notes §10: 32 x DSP + usage in 4% units
        if ((value >> 5) < 4) {
            gDevice.dspUsage[value >> 5] = (uint8_t)((value & 31) * 4);
        }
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

    if ((channel == kHakenCh1) && (status == 0xB0) && (length == 3)) {
        ch1_cc(m[1], m[2]);
    }

    if ((channel == kHakenCh16) && (status == 0xB0) && (length == 3)) {
        ch16_cc(m[1], m[2]);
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

static void read_proc(const MIDIPacketList * list, void * readRef, void * srcRef) {
    (void)readRef;
    (void)srcRef;
    const MIDIPacket * packet = &list->packet[0];
    static uint8_t     running;
    uint32_t           count  = 0;

    for (UInt32 p = 0; p < list->numPackets; p++) {
        uint32_t i = 0;

        while (i < packet->length) {
            uint8_t b = packet->data[i];
            uint8_t m[3];

            if (b == 0xF0) {
                while ((i < packet->length) && (packet->data[i] != 0xF7)) {
                    i++;
                }
                i++;
                continue;
            }

            if (b >= 0xF0) {
                i++;
                continue;
            }

            if (b & 0x80) {
                running = b;
                i++;
            }

            if (running == 0) {
                i++;
                continue;
            }
            uint32_t length = message_length(running);

            m[0] = running;

            for (uint32_t k = 1; k < length; k++) {
                m[k] = (i < packet->length) ? packet->data[i++] : 0;
            }

            message(m, length);
            count++;
        }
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

static uint64_t host_ticks(double ms) {
    static mach_timebase_info_data_t tb;

    if (tb.denom == 0) {
        mach_timebase_info(&tb);
    }
    return (uint64_t)((ms * 1e6) * tb.denom / tb.numer);
}

bool haken_midi_send(const tHakenMessage * m) {
    Byte     buffer[1024];
    uint32_t sent = 0;
    uint64_t now  = mach_absolute_time();
    uint64_t gap  = host_ticks(SEND_GAP_MS);

    if ((gDest == 0) || (m->length == 0)) {
        return false;
    }

    if (gNextSendAt < now) {
        gNextSendAt = now;
    }
    gSegments[gSegmentNext] = (tSendSegment){
        gNextSendAt, m->length / 3, gScheduled
    };
    gSegmentNext            = (gSegmentNext + 1) % SEND_SEGMENTS;
    gScheduled             += m->length / 3;

    while (sent < m->length) {
        MIDIPacketList * list   = (MIDIPacketList *)buffer;
        MIDIPacket *     packet = MIDIPacketListInit(list);

        for (uint32_t k = 0; (k < SEND_PER_LIST) && (sent < m->length) && (packet != NULL); k++) {
            packet       = MIDIPacketListAdd(list, sizeof(buffer), packet, gNextSendAt, 3, &m->bytes[sent]);
            sent        += 3;
            gNextSendAt += gap;
        }

        MIDISend(gOutPort, gDest, list);
    }
    return true;
}

// notes §9: nothing goes out for this long after what was sent last
void haken_midi_pause(double ms) {
    uint64_t now = mach_absolute_time();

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

    if (gDest != 0) {
        MIDIFlushOutput(gDest);
    }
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
