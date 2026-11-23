# Third-Party Software

Third-party libraries are maintained in [SynthLib](https://github.com/chrispurusha/SynthLib) and linked from the
shared checkout beside this project; see SynthLib's THIRD_PARTY.md. The command line tools in `tools/` link only
Apple's frameworks.

## Haken Audio MIDI protocol

The protocol is implemented from Haken Audio's published documentation (`HakenMidi.h`, the EaganMatrix Overlay
Developer's Guide). No part of either is copied into this repository; names of messages follow them so the code can
be read alongside.
