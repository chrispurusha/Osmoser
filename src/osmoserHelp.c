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

#include <stdio.h>
#include <string.h>

#include "osmoserHelp.h"
#include "controlHelp.h"
#include "tooltip.h"

// Notes: Docs/code-notes/osmoserHelp.c.md

#define COUNT(a)    ((uint32_t)(sizeof(a) / sizeof((a)[0])))

/* *INDENT-OFF* */
static const tSynthLibHelp kControls[] = {
    {"OSC 1|OSC 2", "Wave", "The basic tone before the filter: saw is bright, square hollow, triangle soft. LeCaine is a square with five fixed overtones, for an organ-like tone."},
    {"OSC 2|OSC 3", "On", "Switches this oscillator in or out. Off leaves more of the instrument for the rest of the sound."},
    {"OSC 1|OSC 2", "PW", "Pulse width. At 0 a square is even and hollow; more makes it narrower, thinner and more nasal."},
    {"OSC #", "Octave", "Moves this oscillator up or down in whole octaves."},
    {"OSC #", "Semi", "Tunes this oscillator in semitones against the others, for intervals and fuller chords."},
    {"OSC #", "Fine", "A small change of tuning, up to half a semitone. A little against another oscillator gives a slow, warm beating."},
    {"OSC 1|OSC 2", "Stack", "How many copies of this oscillator play together, spread apart by Detune: more is thicker and louder. Two or more switch Unison on. LeCaine plays one."},
    {"OSC 3", "Type", "DSF and INT DSF are sines with overtones added, the second softer on top. PWM is a pulse wave."},
    {"OSC 3", "Shape", "How many overtones DSF and INT DSF have, from a plain sine to bright, or the pulse width of PWM."},
    {"UNISON", "On", "Lets the oscillators stack copies of themselves. Off leaves one of each."},
    {"UNISON", "Detune", "How far the stacked copies spread in pitch: a little is warm, a lot is wide and rough. Does nothing with Stack at 1."},
    {"MIXER", "Osc #", "How loud this oscillator is going into the filter."},
    {"MIXER", "Noise", "How much hiss is mixed in, for breath, wind and percussion."},
    {"FILTER|FILTER 2", "Type", "What the filter takes away. LP cuts the highs, HP the lows, BP both, NOTCH a slice; the shelves turn one end down or up, the ladders are warmer low-passes."},
    {"FILTER|FILTER 2", "Slope", "How sharply the filter cuts: 6 dB is gentle, 48 dB severe. Some types have fewer steps, and the ladders only 24 dB; the button shows what runs."},
    {"FILTER", "Cutoff", "Where the filter starts to cut. On a low-pass, lower is darker and higher brighter."},
    {"FILTER", "Resonance", "Sharpens the sound at the cutoff: a little gives an edge, a lot a whistling peak."},
    {"FILTER", "Env Amt", "How far the filter envelope opens the filter with each note. 0 leaves it still."},
    {"FILTER", "Mod (vi)", "Opens the filter further than Cutoff, or whatever Mod To names. The instrument's mod slider and its knob vi move the same setting."},
    {"FILTER", "Mod To", "What Mod (vi) and the mod slider raise: the cutoff itself, or how far the filter envelope opens it."},
    {"FILTER 2", "On", "Adds a second filter, with the first one's resonance, envelope and touch."},
    {"FILTER 2", "Routing", "SERIES sends filter 1 through filter 2, so both cut. PARALLEL plays the oscillators through each on its own and adds the two."},
    {"FILTER 2", "Cutoff", "How far filter 2 sits above or below filter 1's cutoff. It follows every movement of the first."},
    {"AMP ENV", "Attack", "How long a note takes to reach full level: short is a hard start, long a slow swell."},
    {"AMP ENV", "Decay", "How long the note takes to fall from full level to Sustain."},
    {"AMP ENV", "Sustain", "The level a held note settles at. At 0 it dies away by itself."},
    {"AMP ENV", "Release", "How long the note rings on after the key is let go. Also the instrument's knob iv."},
    {"FILTER ENV", "Attack", "How long the filter takes to open when a note starts."},
    {"FILTER ENV", "Decay", "How long the filter takes to close again to Sustain. Short gives a pluck, long a slow fade into dark."},
    {"FILTER ENV", "Sustain", "How far open the envelope keeps the filter while the key is held."},
    {"FILTER ENV", "Release", "How long the filter takes to close after the key is let go."},
    {"FILTER ENV", "Amount", "How far this envelope opens the filter. The same setting as Env Amt beside the filter."},
    {"MOD ENV", "Attack", "How long the modulating operators take to come up, and the tone with them to brighten."},
    {"MOD ENV", "Decay", "How long the tone takes to fall from its brightest to Sustain. Short gives bells and plucks."},
    {"MOD ENV", "Sustain", "How bright the tone stays while the key is held."},
    {"MOD ENV", "Release", "How long the tone takes to soften after the key is let go."},
    {"MOD ENV", "Amount", "How much of the modulating operators this envelope controls. At 0 the brightness stays the same through the note."},
    {"* ENV", "Curve", "The shape of the attack and decay: LINEAR is even, GENTLE and STEEP ease in and out, STEEP with the quicker middle."},
    {"KEY DEPTH", "Level", "How much the depth of the key sets the loudness. At 0 every touch plays at full level; at 100% a light touch is silent and a deep one loud."},
    {"KEY DEPTH", "Sensitivity", "How far down the key must go for full level. Lower percentages reach it with a lighter touch."},
    {"KEY DEPTH", "Curve", "How the level grows on the way down: SOFT stays quiet until deep, HARD is loud early."},
    {"LFO", "On", "Switches the LFO in: a slow, repeating movement for the pitch, the filter and the pulse width."},
    {"LFO", "Rate", "How fast the movement repeats, from ten seconds a turn to ten turns a second. It starts again with each note."},
    {"LFO", "Shape", "SINE glides up and down. SQUARE jumps between two values, for trills."},
    {"LFO", "Vibrato", "How far the LFO moves the pitch all the time, up to about a semitone."},
    {"LFO", "Aftertouch", "How much vibrato pressing the key further adds."},
    {"LFO", "Cutoff", "How far the LFO moves the filter: a gentle sweep, or a deep wah."},
    {"LFO", "PW", "How far the LFO moves the pulse width of oscillators 1 and 2, for a moving, chorus-like tone."},
    {"CUTOFF MOD", "On", "Lets touch, the keyboard and the mod slider move the filter. Off leaves it to Cutoff and its envelope."},
    {"CUTOFF MOD", "Aftertouch", "How much brighter pressing the key further makes the sound, up to two octaves of cutoff."},
    {"CUTOFF MOD", "Key Depth", "How much brighter playing the key deeper makes the sound, up to two octaves of cutoff."},
    {"CUTOFF MOD", "Key Track", "How closely the cutoff follows the keyboard. At 100% high notes are as bright for their pitch as low ones."},
    {"DELAY", "On", "Switches the echo in. Off frees the memory and work it takes in the instrument."},
    {"DELAY", "Sync", "Sets the echo to a note length at the tempo of the MIDI clock reaching the instrument; 120 BPM with none. OFF uses Time."},
    {"DELAY", "Time", "The gap between echoes while Sync is OFF, up to 0.8 seconds."},
    {"DELAY", "Feedback", "How many times the echo repeats: 0 is one, more goes on and on."},
    {"DELAY", "Mix", "How loud the echoes are."},
    {"REVERB", "On", "Switches the reverb in. Off costs the instrument nothing."},
    {"REVERB", "Type", "SHORT is a small space, LONG a large one that hangs on."},
    {"REVERB", "Decay", "How long the space rings after a note."},
    {"REVERB", "Damping", "How quickly the highs fade from the tail: more is warmer, like a room with soft walls."},
    {"REVERB", "Darkness", "Takes the brightness off the whole reverb."},
    {"REVERB", "Diffuse", "Blurs the first reflections together: less is grainy, more a smooth wash."},
    {"REVERB", "Pre-Delay", "The gap before the reverb starts. More keeps the note itself clear in front."},
    {"REVERB", "HPF", "Takes the lows out of the reverb, so bass notes do not turn to mud."},
    {"REVERB", "Mix", "How much reverb is heard with the sound."},
    {"PLAY", "Mode", "POLY plays chords. MONO plays one note at a time, for basses and leads."},
    {"PLAY", "Mono", "In MONO: LEGATO joins overlapping notes without a new attack, RETRIG starts each afresh, RETRIG LIFT also when you return to a held key."},
    {"PLAY", "Priority", "In MONO, which held key's depth shapes the note: LAST the newest one's, LOUDEST the one pressed deepest."},
    {"PLAY", "Voices", "How many notes can sound at once in POLY. More ask more of the instrument, so watch the DSP figures at the top."},
    {"PLAY", "Glide", "How slowly the pitch slides from one note to the next. 0 is hardly at all."},
    {"OUTPUT", "Pre", "How hard the sound drives the instrument's output stage: louder, then thick and crushed."},
    {"OUTPUT", "Post", "The level after that stage. At the top, strong resonance can distort."},
    {"OUTPUT", "Volume", "The last volume of all. The instrument does not report it, so this is what Osmoser last sent."},
    {"OP #", "Ratio", "This operator's pitch as a multiple of the key's. In one that shapes another, higher ratios give brighter, more bell-like tones."},
    {"OP #", "Fine", "A small change of tuning, up to half a semitone. In an operator that shapes another it makes the tone move slowly."},
    {"OP #", "Level", "How loud this operator is if it is heard, or how strongly it brightens the one it shapes. Algorithm says which."},
    {"OP #", "Bright", "Overtones of this operator's own: at 0 it is a pure sine. Leaving 0 breaks the sound for a moment."},
    {"ALGORITHM", "Algorithm", "Which operator shapes which: in 2>1, operator 2 changes the tone of 1 and only 1 is heard. Changing it rewrites the sound's layout."},
    {"ALGORITHM", "Index (i)", "How strongly all the shaping operators act at once: low is soft and plain, high bright and metallic. Also the instrument's knob i."},
    {"ALGORITHM", "Feedback", "Operator 4 shaping itself: 0 is a sine, the top a bright saw with a little grit. Also the instrument's knob ii."},
    {"ALGORITHM", "Mod (vi)", "Adds to Index, for brightness under the hand. The instrument's mod slider and knob vi move the same setting."},
    {"STRIKE", "Strike (vi)", "How hard the burst of noise hits the body. The instrument's mod slider and knob vi move the same setting."},
    {"STRIKE", "Length", "How long the hit lasts, 1 to 30 ms: short is a hard stick, long a soft beater."},
    {"STRIKE", "Tone", "How bright the hit is. Brighter brings out more of the body's overtones."},
    {"BODY", "Tune", "The pitch of the drum against the key, in semitones."},
    {"BODY", "Spread", "How far apart the overtones are. About 0.6 is like a drum skin; 1 lines them up in tune, like a string."},
    {"BODY", "Inharm", "Pushes the upper overtones sharper and sharper, towards metal and bells."},
    {"BODY", "Decay", "How long the body rings, at middle C. Higher keys ring for less."},
    {"BODY", "Tone", "How loud the overtones are beside the lowest: low is a round thud, high is bright."},
    {"BODY", "Ring", "How long the overtones last beside the lowest. Low leaves only the deep note ringing."},
    {"BODY", "Level", "How loud the body of the drum is."},
    {"SWEEP", "Amount", "How far above its pitch the drum starts before falling to it: more is a more electronic drum."},
    {"SWEEP", "Time", "How long the fall takes. Short is a click, long a swoop."},
    {"NOISE", "Level", "How much of the noise is heard by itself, for snares and breath."},
    {"NOISE", "Decay", "How long the noise lasts after the hit."},
};

// The mode, then the page; "-" is the mode itself
static const tSynthLibHelp kTabs[] = {
    {"HAKEN", "-", "The whole EaganMatrix of whatever sound the instrument is playing."},
    {"SUBTRACTIVE", "-", "An analogue-style synth: oscillators, filters and envelopes. Grey until the instrument holds its layout; a press on a grey control offers to put it there."},
    {"FM", "-", "Four sine operators that shape one another. Grey until the instrument holds its layout; a press on a grey control offers to put it there."},
    {"DRUM", "-", "A tuned drum: a burst of noise striking a ringing body. Grey until the instrument holds its layout; a press on a grey control offers to put it there."},
    {"HAKEN", "CONNECTIONS", "Each part of the sound in words: what goes into it, where it goes and how much."},
    {"HAKEN", "MATRIX", "Every connection at once: sounds down the side, where they go along the top."},
    {"HAKEN", "FORMULAS", "The formulas that the connections multiply by, and how touch, macros and shapes work in them."},
    {"HAKEN", "GLOBAL", "Settings of the whole sound. Nothing here yet."},
    {"SUBTRACTIVE", "OSC", "The oscillators, their stacking and the mixer."},
    {"SUBTRACTIVE", "FILTER", "The two filters."},
    {"SUBTRACTIVE", "ENV", "How the level and the filter move through each note, and how key depth sets the level."},
    {"SUBTRACTIVE", "MOD", "The LFO, and what moves the cutoff."},
    {"SUBTRACTIVE", "FX", "The delay and the reverb."},
    {"*", "GLOBAL", "How the keys play, and the output level."},
    {"FM", "OPERATORS", "The four operators and how they shape one another."},
    {"FM", "ENV", "How the level and the brightness move through each note, and how key depth sets the level."},
    {"DRUM", "DRUM", "The hit, the body, the sweep and the noise."},
};

static const tSynthLibHelp kButtons[] = {
    {NULL, "UNDO", "Takes back the last change made on these pages."},
    {NULL, "REDO", "Puts back the change that was last undone."},
    {NULL, "USED ONLY", "Hides the rows and columns this sound does not use, and draws the rest larger."},
    {NULL, "SHOW ALL", "Shows every row and column again."},
    {NULL, "CHOOSE...", "Opens everything this cell can hold: a formula, a number, or none."},
    {NULL, "MUTE", "Silences this connection and keeps its amount."},
    {NULL, "UNMUTE|MUTED", "Lets this connection sound again."},
    {NULL, "CLEAR", "Empties this cell, which ends the connection."},
    {NULL, "COPY", "Keeps what is in this cell, for PASTE."},
    {NULL, "PASTE", "Puts the copied amount into this cell."},
    {NULL, "OPEN FORMULA", "Shows this cell's formula on the FORMULAS page."},
    {NULL, "CONNECTIONS", "Shows the part this column belongs to on the CONNECTIONS page, in words."},
    {NULL, "CHANGE...", "Makes this part something else: another oscillator, filter, bank or shape."},
    {NULL, "REMOVE", "Ends this connection."},
    {NULL, "EDIT", "Shows this formula on the FORMULAS page. A change reaches every place that uses it."},
    {NULL, "BACK", "Goes back up the list."},
    {NULL, "MORE", "Goes further down the list."},
    {NULL, "Editing PRIMARY|Editing SECONDARY", "Which of a formula's two sets of values the blue labels show. Blend moves the sound from the first to the second."},
    {NULL, "Copy formula from...", "Fills this formula from another, or its second set of values from its first."},
};

static const tSynthLibHelp kFields[] = {
    {"W", "Source", "What W is: a steady 1, 1 only while the key is down, or the output of a shape generator."},
    {"W", "Shape", "The path the shape generator's output takes here: ramps, pulses, a triangle and so on."},
    {"W", "Tap", "Which of the delay's taps W reads."},
    {"W", "Phase", "What shifts the shape along its cycle."},
    {"W", "Height", "How big W is. A negative height turns it upside down."},
    {"W", "Multiply", "Makes W larger or smaller in tens, for amounts past 1 or very fine ones."},
    {"W", "Scale", "What W is multiplied by as well: a macro, or a share for each finger or voice."},
    {"W", "Macro", "The macro that scales W."},
    {"W", "Low note", "The lowest key that gets W."},
    {"W", "High note", "The highest key that gets W."},
    {"W", "Every octave", "Repeats the range of notes in every octave."},
    {"X", "Input", "Which pitch: as it moves, as it was when the key went down, how fast it moves, or how far it has moved since."},
    {"X", "Zero at", "The key at which X is 0."},
    {"X", "Quantize", "Moves X in steps rather than smoothly."},
    {"Y", "Input", "Which aftertouch: as it moves, as it was when the key went down, how fast it moves, or how far it has moved since."},
    {"Z", "Input", "Which depth: as it moves, as it was when the key went down, how fast it moves, or how the key was let go."},
    {"X|Y|Z", "Curve", "The path between the two shelves: straight, bent, or in steps."},
    {"X|Y|Z", "Multiply", "Makes this part larger or smaller in tens."},
    {"X|Y|Z", "Macro", "Puts a macro in the hand's place, so a knob does what the touch did."},
    {"X|Y|Z", "Shelves", "How the touch becomes a value: the left end is the lightest or lowest, the right end the most, and each end's height is what comes out there."},
    {"FORMULA", "Operator", "How W, X, Y and Z are joined. Multiplied by a gate, nothing sounds without a key; added, each has its own say."},
    {"FORMULA", "Ancillary #", "One more step on the result, with the value below it."},
    {"FORMULA", "by", "The value that step uses: a number, the clock, or another formula."},
    {"FORMULA", "Applies to", "Whether those steps work on the whole formula or on one part of it."},
    {"FORMULA", "Lookup", "Passes the result through a drawn graph."},
    {"FORMULA", "kHz to note", "Turns a pitch in kHz into a note number."},
    {"FORMULA", "Interpolation", "Smooths every change: 0 is immediate, more is slower and rounder."},
    {"FORMULA", "Persistence", "Slows the falls only, so a value dies away after the key is let go: a release."},
    {"FORMULA", "Blend", "What moves the formula from its first set of values to its second."},
    {"FORMULA", "formula|macro", "The one that does the blending."},
    {"FORMULA", "curve", "How the blend moves from one set to the other."},
    {"FORMULA", "from", "Where in the travel the blend begins."},
    {"FORMULA", "to", "Where in the travel the blend is complete."},
};

static const tSynthLibHelp kParts[] = {
    {NULL, "DSF|Int DSF", "An oscillator: a sine with as many overtones as you give it."},
    {NULL, "Jenny", "An oscillator that follows another's pitch, each of its cycles dying away."},
    {NULL, "Phase", "An oscillator of plain ramps or a triangle, or seven ramps spread apart."},
    {NULL, "Seeded noise|Noise", "Noise that is the same each time from the same seed."},
    {NULL, "Low pass|LP|LP 1-pole", "A filter that takes the highs away."},
    {NULL, "High pass|HP|HP 1-pole", "A filter that takes the lows away."},
    {NULL, "Band pass|BP", "A filter that keeps only what is near its pitch."},
    {NULL, "Notch", "A filter that takes away what is near its pitch."},
    {NULL, "All pass|AllPass", "Keeps every pitch and shifts their timing. Mixed with the plain sound it makes a phaser."},
    {NULL, "Low shelf|LoShelf", "Turns the lows up or down."},
    {NULL, "High shelf|HiShelf", "Turns the highs up or down."},
    {NULL, "Multiplier|Multiply", "Multiplies two sounds together, a ring modulator: clangs and bells."},
    {NULL, "Tanh", "Drives the sound into soft distortion."},
    {NULL, "BitCrush", "Makes the sound coarse and digital."},
    {NULL, "Shift|Grain", "Moves a sound's pitch by cutting it into short grains."},
    {NULL, "PWM", "An oscillator: a pulse wave whose width can move."},
    {NULL, "Ladder", "The warm, resonant low-pass of older analogue synths."},
    {NULL, "BiqBank|BiqGraph", "A set of resonators that ring at pitches of their own when a sound strikes them."},
    {NULL, "BiqMouth", "Resonators placed like those of a mouth, for vowels."},
    {NULL, "SineBank", "A set of sines, each at a pitch of its own."},
    {NULL, "WaveBank", "Up to five analogue-style waves at once."},
    {NULL, "HarMan", "Plays the overtones of a built-in analysed sound."},
    {NULL, "CVC", "Sends control voltages to outside equipment, not sound."},
    {NULL, "Kinetic", "A weight on a spring that is pushed, struck or bowed."},
    {NULL, "VoiceDelay", "An echo for each voice."},
    {NULL, "SummedDelay", "One echo that every voice shares."},
    {NULL, "MicroDelay", "Very short delays, for the strings and pipes of plucked and blown sounds."},
    {NULL, "FormulaDelay", "Delays values rather than sound."},
    {NULL, "cont", "A shape that repeats over and over: an LFO."},
    {NULL, "1-shot", "A shape that runs once each time it is started: an envelope."},
    {NULL, "phase", "A shape whose place in its cycle is set from outside."},
    {NULL, "dual", "Two shapes in one, each with a speed of its own, started by each key."},
};

// The unit, then the name matrixWords.c gives the column
static const tSynthLibHelp kInputs[] = {
    {NULL, "phase modulation", "A sound here shapes this one's tone, as in FM: more is brighter and more metallic."},
    {NULL, "sound in*|first sound|second sound", "The sound this part works on."},
    {"kHz", "pitch*", "The pitch this part sounds at."},
    {NULL, "pitch, times*", "The pitch as a multiple of another."},
    {NULL, "harmonics up to", "The pitch above which there are no overtones."},
    {NULL, "harmonics", "How many overtones: 0 is a plain sine."},
    {NULL, "cutoff", "Where the filter begins to cut."},
    {"kHz", "centre|corner", "The pitch the filter works around."},
    {NULL, "width|width, 0 rings", "How wide the filter or resonator is: 1 is mild, and near 0 it rings."},
    {NULL, "width spread*", "Widens the higher resonators, so the upper overtones die away sooner."},
    {NULL, "level spread", "Makes the higher overtones quieter than the lowest."},
    {NULL, "spacing", "How far apart the overtones are. 1 puts them in tune."},
    {NULL, "spacing, curved", "Pushes the higher overtones sharper and sharper, towards bells and metal."},
    {NULL, "even or odd", "The balance between the even and the odd overtones."},
    {NULL, "level", "How loud this oscillator is. Empty, it is silent."},
    {NULL, "duty|pulse width", "How narrow the pulse is: narrower is thinner and more nasal."},
    {NULL, "towards triangle", "Rounds the pulse off towards a triangle."},
    {NULL, "drive", "How hard the sound is pushed into the distortion."},
    {NULL, "makeup", "The level after the distortion."},
    {NULL, "crush", "How coarse the sound becomes."},
    {NULL, "seed|new seed", "Where the noise starts from: the same seed gives the same noise."},
    {NULL, "decay speed", "How quickly each cycle dies away."},
    {"Hz", "spread", "How far apart its seven ramps are: more is wider."},
    {NULL, "the sound's own pitch", "The pitch of the sound that comes in, which the shift works from."},
    {NULL, "mouth shape", "Which vowel."},
    {NULL, "formants*", "Moves the mouth's resonances: up is smaller, down larger."},
    {NULL, "place in the sample", "Where in the analysed sound it plays."},
    {NULL, "spectrum stretch", "Spreads the overtones apart or draws them together."},
    {NULL, "voltage #", "One of eight voltages for outside equipment."},
    {NULL, "push", "What moves the weight: a sound or a hit."},
    {NULL, "bow speed", "How fast the bow is drawn across it."},
    {NULL, "friction", "How strongly the bow grips."},
    {NULL, "time*|delay of the second", "How long the delay is."},
    {NULL, "tap #|micro delay tap", "Where in the delay this tap listens."},
    {NULL, "hold", "Keeps what is in the delay and goes round it again."},
    {NULL, "value in #", "A value to be delayed."},
    {"Hz", "speed|second speed", "How fast the shape runs."},
    {NULL, "start", "Starts the shape again."},
    {NULL, "phase", "Where the shape is in its cycle."},
    {NULL, "which response*", "Which of the sound's four loaded responses is heard."},
    {NULL, "mix", "How much of this effect is heard."},
    {NULL, "left|right", "What goes here is heard on this side."},
    {NULL, "dry share", "How much of the sound goes past the effects."},
};
/* *INDENT-ON* */

// Only the table given: the shared words are about a synth's own dials (notes §1)
static const char * find(const tSynthLibHelp * rows, uint32_t count, const char * section, const char * label) {
    for (uint32_t i = 0; i < count; i++) {
        if (((rows[i].section == NULL) || synthlib_help_matches(rows[i].section, section)) && synthlib_help_matches(rows[i].label, label)) {
            return rows[i].help;
        }
    }

    return NULL;
}

const char * help_control(const char * section, const char * label) {
    return find(kControls, COUNT(kControls), section, label);
}

const char * help_tab(const char * mode, const char * page) {
    return find(kTabs, COUNT(kTabs), mode, (page != NULL) ? page : "-");
}

const char * help_button(const char * text) {
    return find(kButtons, COUNT(kButtons), "", text);
}

const char * help_field(const char * box, const char * label) {
    while (*label == ' ') {   // the ones that belong to the field above
        label++;
    }
    return find(kFields, COUNT(kFields), box, label);
}

const char * help_part(const char * type) {
    return find(kParts, COUNT(kParts), "", type);
}

const char * help_input(const tMwInput * in) {
    return find(kInputs, COUNT(kInputs), in->unit, in->name);
}

const char * help_row(int row) {
    if (row == 0) {
        return "Hiss. It is heard only where a cell sends it.";
    }

    if (row <= 8) {
        return "What this part puts out. Each cell to the right sends some of it somewhere.";
    }

    if (row <= 12) {
        return "What this row carries, sound from outside, the sum of the voices or the delay's taps, for the cells to send somewhere.";
    }

    if (row <= 14) {
        return "Adds a value straight to a column, with no sound in it: a pitch, a cutoff, a level.";
    }
    return (row == 15) ? "Takes a value away from a column." : "Multiplies everything else in the column by a value.";
}

void help_tip(tRectangle area, const char * name, const char * help) {
    char text[480];

    if (!tooltip_wanted(area) || ((name == NULL) && (help == NULL))) {
        return;
    }
    snprintf(text, sizeof(text), "%s%s%s", (name != NULL) ? name : "", ((name != NULL) && (help != NULL)) ? "\n" : "", (help != NULL) ? help : "");
    tooltip_at(area, text);
}
