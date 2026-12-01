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
// Notes: Docs/code-notes/osmose_probe.c.md - "// notes §k" refers there.

#include <CoreMIDI/CoreMIDI.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define CHANNEL_16              (15)
#define CC_BANK_H               (0)
#define CC_BANK_L               (32)
#define CC_STREAM               (56)
#define CC_VERS_HI              (102)
#define CC_VERS_LO              (103)
#define CC_CVC_HI               (104)
#define CC_TASK                 (109)
#define STREAM_END              (127)
#define STREAM_MAX_BYTES        (1024)
#define NAME_MAX_LENGTH         (256)

#define TASK_CONFIG_TO_MIDI     (16)
#define TASK_USER_TO_MIDI       (32)
#define TASK_SYS_TO_MIDI        (39)

#define SILENCE_ENDS_REPLY_S    (1.5)

// Names of the channel 16 controllers, from HakenMidi.h's SSL_ch16; NULL where it has none.
static const char *const kCh16Names[128] = {
    [0]   = "BankH",   [1]   = "Mod",       [2]   = "Breath",    [4]   = "Foot",         [6]   = "DataH",
    [7]   = "Vol",     [8]   = "OctShift",  [9]   = "MonoSw",    [10]  = "FineTune",     [11]  = "Express",
    [12]  = "i",       [13]  = "ii",        [14]  = "iii",       [15]  = "iv",           [16]  = "v",
    [17]  = "vi",      [18]  = "Post",      [19]  = "AudIn",     [20]  = "Reci1",        [21]  = "Reci2",
    [22]  = "Reci3",   [23]  = "Reci4",     [24]  = "ReciMix",   [25]  = "RoundRate",    [26]  = "Pre",
    [27]  = "Atten",   [28]  = "RndIni",    [29]  = "Jack1",     [30]  = "Jack2",        [31]  = "Advance",
    [32]  = "BankL",   [34]  = "FormSel",   [35]  = "FormCopy",  [36]  = "MacrUses",     [37]  = "PedTyp",
    [38]  = "DataL",   [40]  = "Row",       [41]  = "Col",       [42]  = "MatDecLo",     [43]  = "MatDecHi",
    [44]  = "MatVal",  [45]  = "MatOp",     [46]  = "Neighbor",  [47]  = "ModMatInd",    [48]  = "ModMatVal",
    [51]  = "Grid",    [56]  = "Stream",    [57]  = "AnlysName", [59]  = "MiniMicro_LB",
    [67]  = "HpLevel", [68]  = "LineLevel", [69]  = "Sos2",      [70]  = "Actuatn",      [71]  = "PolyTrad",
    [72]  = "PolyDsp", [73]  = "PolyCvc",   [74]  = "ccY",       [75]  = "Test",         [76]  = "Min1",
    [77]  = "Max1",    [78]  = "Min2",      [79]  = "Max2",      [80]  = "QBias",        [82]  = "LpDetect",
    [83]  = "EqTilt",  [84]  = "EqFrq",     [85]  = "EqMix",     [86]  = "FracPed",      [87]  = "Frac",
    [88]  = "MSpL",    [89]  = "MSpH",      [90]  = "ThrDrv",    [91]  = "AtkCut",       [92]  = "RatMkp",
    [93]  = "CoThMix", [95]  = "Reci5",     [96]  = "Reci6",     [97]  = "FracPedEx",    [98]  = "NrpnL",
    [99]  = "NrpnH",   [100] = "RpnL",      [101] = "RpnH",      [102] = "VersHi",       [103] = "VersLo",
    [104] = "CVCHi",   [105] = "CVCMed",    [106] = "CVCLo",     [107] = "Cont",         [109] = "Task",
    [110] = "DInfo",   [111] = "LedAes",    [112] = "Store",     [113] = "SNBN",         [114] = "UsgDisp",
    [115] = "LogDump", [116] = "Editor",    [118] = "EdReply",   [119] = "ArcCnt",       [120] = "SoundOff",
    [122] = "CRC0",    [123] = "CRC1",      [124] = "CRC2",      [125] = "CRC3",         [126] = "CRC4",
    [127] = "MPE",
};

// Stream names, from HakenMidi.h's SSL_streams.
static const char *const kStreamNames[] = {
    "Name",       "ConText",      "Graph",        "GraphO1",    "GraphO2",     "GraphT0",   "GraphT1",
    "Log",        "UpdF2",        "DemoAst",      "Float",      "Kinetic",     "BiqSin",    "Sys",
    "Conv",       "Thumbnail",    "MacroH",       "MacroL",     "MacrUses",    "Form_Poke", "Mat_Poke",
    "Graph_Poke", "GraphO1_Poke", "GraphO2_Poke", "Kinet_Poke", "BiqSin_Poke", "Conv_Poke", "AnlysName",
};

// The ccTask values worth naming in a log; the full list is HakenMidi.h's SSL_ccTask.
static const char * task_name(uint8_t value) {
    switch (value) {
        case 4:  return "downloadOkData";

        case 5:  return "archiveOk";

        case 6:  return "archiveFail";

        case 16: return "configToMidi";

        case 22: return "txtToMidi";

        case 23: return "helloWorld";

        case 32: return "userToMidi";

        case 39: return "sysToMidi";

        case 40: return "endSysNames";

        case 49: return "beginSysNames";

        case 54: return "beginUserNames";

        case 55: return "endUserNames";

        default: return NULL;
    }
}

// The hardware field in the top five bits of CVCHi (Overlay Guide §6.1.9).
static const char * hardware_name(uint8_t field) {
    switch (field) {
        case 1:  return "Continuum full, light action";

        case 2:  return "Continuum half, light action";

        case 3:  return "Continuum full, classic action";

        case 4:  return "Continuum half, classic action";

        case 5:  return "ContinuuMini";

        case 6:  return "Osmose";

        case 7:  return "Slim 22";

        case 8:  return "Slim 46";

        case 9:  return "Slim 70";

        case 10: return "EaganMatrix Module";

        case 11: return "EaganMatrix Micro";

        default: return "unknown";
    }
}

typedef struct {
    int      stream;                    // -1 when no stream is open
    uint8_t  bytes[STREAM_MAX_BYTES];
    uint32_t length;
    uint8_t  versionHi;
    bool     haveVersionHi;
} tDecoder;

static tDecoder       gDecoder = {.stream = -1};
static bool           gRaw     = false;
static _Atomic double gLastReceived;
static _Atomic bool   gReplyStarted;
static bool           gPacketHadData;

static double         gStart;

static double now_seconds(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}

static bool is_text_stream(int stream) {
    return (stream == 0) || (stream == 1) || (stream == 7) || (stream == 27);
}

static bool is_poke_stream(int stream) {
    return (stream >= 19) && (stream <= 26);
}

static void flush_stream(void) {
    tDecoder *   d    = &gDecoder;

    if (d->stream < 0) {
        return;
    }
    const char * name = (d->stream < (int)(sizeof(kStreamNames) / sizeof(kStreamNames[0]))) ? kStreamNames[d->stream] : "?";

    printf("  stream %d %s (%u bytes): ", d->stream, name, d->length);

    if (is_text_stream(d->stream)) {
        putchar('"');

        for (uint32_t i = 0; i < d->length; i++) {
            uint8_t c = d->bytes[i];

            if (c == 0) {
                continue;
            }

            if (c == '\n') {
                fputs("\\n", stdout);
            } else {
                putchar(((c >= 32) && (c < 127)) ? c : '.');
            }
        }

        putchar('"');
    } else if ((d->stream == 10) && (d->length >= 6)) {   // notes §4
        uint64_t bits = 0;
        float    value;
        uint32_t word;

        for (int i = 0; i < 6; i++) {
            bits |= (uint64_t)(d->bytes[i] & 0x3F) << (6 * i);
        }

        word = (uint32_t)bits;
        memcpy(&value, &word, sizeof(value));
        printf("t=%.3f %g%s", now_seconds() - gStart, value, ((bits >> 32) & 1) ? " (finger down)" : "");
    } else if (is_poke_stream(d->stream)) {
        for (uint32_t i = 0; (i + 1) < d->length; i += 2) {
            printf("%u=%u ", d->bytes[i], d->bytes[i + 1]);
        }
    } else {
        for (uint32_t i = 0; i < d->length; i++) {
            printf("%u ", d->bytes[i]);
        }
    }
    putchar('\n');
    d->stream = -1;
    d->length = 0;
}

static void stream_append(uint8_t value) {
    tDecoder * d = &gDecoder;

    if ((d->stream >= 0) && (d->length < STREAM_MAX_BYTES)) {
        d->bytes[d->length++] = value;
    }
}

static void print_ch16_cc(uint8_t cc, uint8_t value) {
    tDecoder *   d    = &gDecoder;
    const char * name = kCh16Names[cc];

    if (cc == CC_STREAM) {
        flush_stream();

        if (value != STREAM_END) {
            d->stream = value;
            d->length = 0;
        }
        return;
    }
    printf("ch16 cc%-3u %-9s %3u", cc, (name != NULL) ? name : "", value);

    if (cc == CC_TASK) {
        const char * task = task_name(value);

        if (task != NULL) {
            printf("  (%s)", task);
        }
    } else if (cc == CC_VERS_HI) {
        d->versionHi     = value;
        d->haveVersionHi = true;
    } else if ((cc == CC_VERS_LO) && d->haveVersionHi) {
        printf("  (firmware %.2f)", ((128.0 * d->versionHi) + value) / 100.0);
    } else if (cc == CC_CVC_HI) {
        printf("  (%s)", hardware_name(value >> 2));
    }
    putchar('\n');
}

// notes §3
static bool is_heartbeat(const uint8_t * m, uint32_t length) {
    if ((length < 3) || ((m[0] & 0xF0) != 0xB0)) {
        return false;
    }
    uint8_t channel = m[0] & 0x0F;

    if (channel == 0) {
        return m[1] == 82;
    }
    return (channel == CHANNEL_16) && ((m[1] == 82) || (m[1] == 111) || (m[1] == 114) || (m[1] == 118));
}

// notes §1
static void decode_message(const uint8_t * m, uint32_t length) {
    uint8_t status  = m[0] & 0xF0;
    uint8_t channel = m[0] & 0x0F;

    if (gRaw) {
        printf("    raw");

        for (uint32_t i = 0; i < length; i++) {
            printf(" %02X", m[i]);
        }

        putchar('\n');
    }

    if (channel == CHANNEL_16) {
        if ((status == 0xA0) && (length >= 3)) {
            stream_append(m[1]);
            stream_append(m[2]);
            return;
        }

        if ((status == 0xD0) && (length >= 2)) {
            stream_append(m[1]);
            return;
        }

        if ((status == 0xB0) && (length >= 3)) {
            print_ch16_cc(m[1], m[2]);
            return;
        }
    }
    flush_stream();

    switch (status) {
        case 0xB0: printf("ch%-2u cc%-3u %3u\n", channel + 1, m[1], m[2]);
            break;
        case 0xC0: printf("ch%-2u program %u\n", channel + 1, m[1]);
            break;
        case 0x90: printf("ch%-2u note on  %u %u\n", channel + 1, m[1], m[2]);
            break;
        case 0x80: printf("ch%-2u note off %u %u\n", channel + 1, m[1], m[2]);
            break;
        case 0xA0: printf("ch%-2u poly pressure %u %u\n", channel + 1, m[1], m[2]);
            break;
        case 0xD0: printf("ch%-2u pressure %u\n", channel + 1, m[1]);
            break;
        case 0xE0: printf("ch%-2u bend %d\n", channel + 1, ((m[2] << 7) | m[1]) - 0x2000);
            break;
        default:
            printf("system");

            for (uint32_t i = 0; i < length; i++) {
                printf(" %02X", m[i]);
            }

            putchar('\n');
            break;
    }
}

static uint32_t message_length(uint8_t status) {
    switch (status & 0xF0) {
        case 0xC0:
        case 0xD0:
            return 2;

        case 0xF0:
            return 1;

        default:
            return 3;
    }
}

static void read_proc(const MIDIPacketList * list, void * readRef, void * srcRef) {
    (void)readRef;
    (void)srcRef;
    const MIDIPacket * packet = &list->packet[0];
    static uint8_t     running;

    for (UInt32 p = 0; p < list->numPackets; p++) {
        const uint8_t * data = packet->data;
        uint32_t        i    = 0;

        while (i < packet->length) {
            uint8_t message[3];

            if (data[i] == 0xF0) {   // sysex: skip it whole, this protocol never uses it live
                while ((i < packet->length) && (data[i] != 0xF7)) {
                    i++;
                }
                i++;
                continue;
            }

            if (data[i] >= 0xF8) {   // real time: ignore
                i++;
                continue;
            }

            if (data[i] & 0x80) {
                running = data[i++];
            }

            if (running == 0) {
                i++;
                continue;
            }
            uint32_t length = message_length(running);

            message[0] = running;

            for (uint32_t k = 1; k < length; k++) {
                message[k] = (i < packet->length) ? data[i++] : 0;
            }

            if (!is_heartbeat(message, length)) {
                gPacketHadData = true;
            }
            decode_message(message, length);
        }
        packet = MIDIPacketNext(packet);
    }

    fflush(stdout);

    if (gPacketHadData) {
        atomic_store(&gLastReceived, now_seconds());
        atomic_store(&gReplyStarted, true);
        gPacketHadData = false;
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

static void list_ports(void) {
    char name[NAME_MAX_LENGTH];

    printf("Inputs (the instrument sends on these):\n");

    for (ItemCount i = 0; i < MIDIGetNumberOfSources(); i++) {
        endpoint_name(MIDIGetSource(i), name, sizeof(name));
        printf("  %s\n", name);
    }

    printf("Outputs (we send on these):\n");

    for (ItemCount i = 0; i < MIDIGetNumberOfDestinations(); i++) {
        endpoint_name(MIDIGetDestination(i), name, sizeof(name));
        printf("  %s\n", name);
    }
}

// notes §2
static const char *const kDefaultPorts[] = {"haken", "EaganMatrix", "Continuum"};

static MIDIEndpointRef find_endpoint_named(bool source, const char * wanted, char * found, size_t size) {
    ItemCount count = source ? MIDIGetNumberOfSources() : MIDIGetNumberOfDestinations();

    for (ItemCount i = 0; i < count; i++) {
        MIDIEndpointRef endpoint = source ? MIDIGetSource(i) : MIDIGetDestination(i);

        endpoint_name(endpoint, found, size);

        if (strcasestr(found, wanted) != NULL) {
            return endpoint;
        }
    }

    found[0] = '\0';
    return 0;
}

static MIDIEndpointRef find_endpoint(bool source, const char * wanted, char * found, size_t size) {
    if (wanted != NULL) {
        return find_endpoint_named(source, wanted, found, size);
    }

    for (size_t i = 0; i < sizeof(kDefaultPorts) / sizeof(kDefaultPorts[0]); i++) {
        MIDIEndpointRef endpoint = find_endpoint_named(source, kDefaultPorts[i], found, size);

        if (endpoint != 0) {
            return endpoint;
        }
    }

    return 0;
}

static void send_ch16_cc(MIDIPortRef port, MIDIEndpointRef dest, uint8_t cc, uint8_t value) {
    Byte             buffer[64];
    MIDIPacketList * list   = (MIDIPacketList *)buffer;
    MIDIPacket *     packet = MIDIPacketListInit(list);
    Byte             msg[3] = {0xB0 | CHANNEL_16, cc, value};

    MIDIPacketListAdd(list, sizeof(buffer), packet, 0, sizeof(msg), msg);
    MIDISend(port, dest, list);
    printf(">> sent ch16 cc%u %u\n", cc, value);
}

static void send_raw(MIDIPortRef port, MIDIEndpointRef dest, int count, char ** hex) {
    Byte             buffer[1024];
    Byte             bytes[512];
    int              length = 0;
    MIDIPacketList * list   = (MIDIPacketList *)buffer;
    MIDIPacket *     packet = MIDIPacketListInit(list);

    for (int i = 0; (i < count) && (length < (int)sizeof(bytes)); i++) {
        bytes[length++] = (Byte)strtoul(hex[i], NULL, 16);
    }

    MIDIPacketListAdd(list, sizeof(buffer), packet, 0, (ByteCount)length, bytes);
    MIDISend(port, dest, list);
    printf(">> sent %d bytes\n", length);
}

static void run_for(double seconds, bool stopOnSilence) {
    double start = now_seconds();

    while ((now_seconds() - start) < seconds) {
        double left = seconds - (now_seconds() - start);

        CFRunLoopRunInMode(kCFRunLoopDefaultMode, (left < 0.1) ? left : 0.1, false);   // short waits stay short

        if (stopOnSilence && atomic_load(&gReplyStarted) && ((now_seconds() - atomic_load(&gLastReceived)) > SILENCE_ENDS_REPLY_S)) {
            break;
        }
    }
    flush_stream();
    fflush(stdout);
}

static void usage(void) {
    fprintf(stderr,
            "usage: osmose_probe [-p port] [-r] command [seconds]\n"
            "  list        list MIDI inputs and outputs\n"
            "  monitor     decode everything the instrument sends (default 30 s)\n"
            "  config      ask for the current preset's configuration (ch16 Task 16)\n"
            "  usernames   ask for the user preset names (ch16 Task 32)\n"
            "  sysnames    ask for the system preset names (ch16 Task 39)\n"
            "  seq \"HEX..\" ms ...  send each group of bytes, then listen for ms\n"
            "  send HEX..  send raw bytes (e.g. BF 38 14 AF 4A 05), then show the reply.\n"
            "              WRITES to the edit buffer - never use it to store\n"
            "  -p port     part of the port name (default: the first named haken, EaganMatrix or Continuum)\n"
            "  -r          also print every message's raw bytes\n"
            "Only send writes; nothing here stores to flash.\n");
}

int main(int argc, char ** argv) {
    const char *    wanted  = NULL;
    int             arg     = 1;

    while ((arg < argc) && (argv[arg][0] == '-')) {
        if ((strcmp(argv[arg], "-p") == 0) && ((arg + 1) < argc)) {
            wanted = argv[arg + 1];
            arg   += 2;
        } else if (strcmp(argv[arg], "-r") == 0) {
            gRaw = true;
            arg++;
        } else {
            usage();
            return 2;
        }
    }

    if (arg >= argc) {
        usage();
        return 2;
    }
    const char *    command = argv[arg];
    double          seconds = ((arg + 1) < argc) ? atof(argv[arg + 1]) : 0.0;

    if (strcmp(command, "list") == 0) {
        list_ports();
        return 0;
    }
    uint8_t         task    = 0;

    if (strcmp(command, "config") == 0) {
        task = TASK_CONFIG_TO_MIDI;
    } else if (strcmp(command, "usernames") == 0) {
        task = TASK_USER_TO_MIDI;
    } else if (strcmp(command, "sysnames") == 0) {
        task = TASK_SYS_TO_MIDI;
    } else if (strcmp(command, "send") == 0) {
        task = 0xFF;
    } else if (strcmp(command, "seq") == 0) {
        task = 0xFE;
    } else if (strcmp(command, "monitor") != 0) {
        usage();
        return 2;
    }
    char            sourceName[NAME_MAX_LENGTH];
    char            destName[NAME_MAX_LENGTH];
    MIDIEndpointRef source  = find_endpoint(true, wanted, sourceName, sizeof(sourceName));
    MIDIEndpointRef dest    = find_endpoint(false, wanted, destName, sizeof(destName));

    if (source == 0) {
        fprintf(stderr, "No MIDI input matching %s; try 'osmose_probe list'.\n", (wanted != NULL) ? wanted : "the instrument");
        return 1;
    }

    if ((task != 0) && (dest == 0)) {
        fprintf(stderr, "No MIDI output matching %s; try 'osmose_probe list'.\n", (wanted != NULL) ? wanted : "the instrument");
        return 1;
    }
    MIDIClientRef   client;
    MIDIPortRef     inPort;
    MIDIPortRef     outPort;

    MIDIClientCreate(CFSTR("osmose_probe"), NULL, NULL, &client);
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    MIDIInputPortCreate(client, CFSTR("in"), read_proc, NULL, &inPort);
#pragma clang diagnostic pop
    MIDIOutputPortCreate(client, CFSTR("out"), &outPort);
    MIDIPortConnectSource(inPort, source, NULL);

    printf("Listening on \"%s\"", sourceName);

    if (dest != 0) {
        printf(", sending on \"%s\"", destName);
    }
    printf("\n");

    gStart = now_seconds();

    if (task == 0xFE) {   // notes §5
        for (int i = arg + 1; (i + 1) < argc; i += 2) {
            char * words[64];
            int    n    = 0;
            char * copy = strdup(argv[i]);

            for (char * w = strtok(copy, " "); (w != NULL) && (n < 64); w = strtok(NULL, " ")) {
                words[n++] = w;
            }

            send_raw(outPort, dest, n, words);
            run_for(atof(argv[i + 1]) / 1000.0, false);
            free(copy);
        }
    } else if (task == 0xFF) {
        send_raw(outPort, dest, argc - arg - 1, &argv[arg + 1]);
        run_for(3.0, true);
    } else if (task == 0) {
        run_for((seconds > 0.0) ? seconds : 30.0, false);
    } else {
        send_ch16_cc(outPort, dest, CC_TASK, task);
        run_for((seconds > 0.0) ? seconds : 20.0, true);

        if (!atomic_load(&gReplyStarted)) {
            printf("No reply. Is the Haken Editor running? It holds the port.\n");
        }
    }
    MIDIClientDispose(client);
    return 0;
}
