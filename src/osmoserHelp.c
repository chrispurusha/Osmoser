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
    // The HAKEN mode's pages
    {"IN", "Pre", "How loud the voices are going into everything on this page. High levels are held back by the limiter and grow thick."},
    {"COMPRESSOR", "Type", "COMPRESSOR evens out loud and soft. TANH is a soft distortion, warm at low Drive and crushed at high."},
    {"COMPRESSOR", "Threshold", "The level above which the compressor turns the sound down. Lower catches more of it."},
    {"COMPRESSOR", "Attack", "How quickly the compressor acts: slower lets the start of each note through."},
    {"COMPRESSOR", "Ratio", "How firmly what is over the threshold is held down."},
    {"COMPRESSOR", "Drive", "How hard the sound is pushed into the distortion."},
    {"COMPRESSOR", "Makeup", "The level after the distortion, to match it to the clean sound."},
    {"COMPRESSOR", "Mix", "How much of the compressed or distorted sound is heard. 0 leaves the sound as it was."},
    {"RECIRCULATOR", "Recirc", "Switches the reverb or echo in. Off frees the work it takes in the instrument."},
    {"RECIRCULATOR", "Type", "Two reverbs and five echoes. The dials beside it change their meaning with it."},
    {"RECIRCULATOR", "Diffuse", "Blurs the first reflections together: less is grainy, more a smooth wash."},
    {"RECIRCULATOR", "Damping", "How quickly the highs fade from the tail: more is warmer."},
    {"RECIRCULATOR", "Darkness", "Takes the brightness off the whole reverb."},
    {"RECIRCULATOR", "Decay", "How long the space rings after a note."},
    {"RECIRCULATOR", "Pre-delay", "The gap before the reverb starts. More keeps the note itself clear in front."},
    {"RECIRCULATOR", "High pass", "Takes the lows out of the reverb or echo, so bass notes do not turn to mud."},
    {"RECIRCULATOR", "Low pass", "Takes the highs out of the echo, a little more each time round."},
    {"RECIRCULATOR", "Mod depth", "How far the echo's time drifts to and fro, which bends its pitch: a chorus at short times."},
    {"RECIRCULATOR", "Mod rate", "How fast the echo's time drifts."},
    {"RECIRCULATOR", "Noise", "How much the echo's time wanders at random."},
    {"RECIRCULATOR", "Offset", "How far the left and right echoes are apart."},
    {"RECIRCULATOR", "Feedback", "How many times the echo repeats: 0 is one, more goes on and on."},
    {"RECIRCULATOR", "Time", "The gap between echoes."},
    {"RECIRCULATOR", "Mix", "How much reverb or echo is heard with the sound."},
    {"RECIRC COLUMNS", "1st moves", "Which recirculator dial the matrix's first recirculator column moves, so that touch or a shape can play it."},
    {"RECIRC COLUMNS", "2nd moves", "Which recirculator dial the matrix's second recirculator column moves."},
    {"TILT EQ", "Tilt", "Leans the sound towards the lows or the highs about Frequency. The middle is flat."},
    {"TILT EQ", "Frequency", "The pitch the tilt turns about."},
    {"TILT EQ", "Mix", "How much of the tilted sound is heard. At 0 the tilt does nothing."},
    {"OUT", "Post", "The level after everything here. At the top, strong resonance can distort."},
    {"PRE RECIRC", "Response", "Which of the four responses below colours the sound before the recirculator."},
    {"PRE RECIRC", "Mix", "How much of the coloured sound goes on to the recirculator. 0 leaves it out."},
    {"POST RECIRC", "Response", "Which of the four responses below colours the sound after the recirculator."},
    {"POST RECIRC", "Mix", "How much of the coloured sound is heard. 0 leaves it out."},
    {"PHASE", "Phase fix", "Keeps the coloured sound in step with the plain one, so a part mix does not thin it."},
    {"RESPONSE #", "Sound", "The object whose ring the sound takes on, as if it were played through it."},
    {"RESPONSE #", "Length", "How much of the ring is kept: short is a tap, full the whole of it."},
    {"RESPONSE #", "Tune", "Raises or lowers the ring's own pitch. The middle is as recorded."},
    {"RESPONSE #", "Width", "How wide the ring is between left and right. The middle is as recorded."},
    {"RESPONSE #", "Left", "How loud this response is on the left."},
    {"RESPONSE #", "Right", "How loud this response is on the right."},
    {"MACROS", "*", "One of the six knobs this sound gives a job to. What it moves is up to the formulas that use it, and PRESETS has its name."},
    {"VOICES", "Polyphony", "How many notes can sound at once. More ask more of the instrument, so watch the DSP figures at the top."},
    {"VOICES", "More voices", "Lets the instrument play more notes than usual, if the sound is light enough for it."},
    {"VOICES", "More speed", "Lets the instrument run faster for a heavy sound, at the cost of some of its checks."},
    {"VOICES", "Priority", "Which note gives way when there are more than Polyphony allows. TOP keeps the highest notes."},
    {"MONO", "Mono", "On, notes close together share one voice and slide. Interval says how close."},
    {"MONO", "Function", "How one note becomes the next while Mono is on: a glide, or a new start, and whether depth or time decides it."},
    {"MONO", "Interval", "How close two notes must be to share a voice. Further apart they play together."},
    {"AUDIO IN", "Level", "How loud sound from the instrument's audio input is, for the matrix to use."},
    {"TUNING", "Octave", "Moves the whole keyboard up or down by octaves."},
    {"TUNING", "Transpose", "Moves the whole keyboard in semitones."},
    {"TUNING", "Fine", "Tunes the whole instrument, up to 60 cents either way."},
    {"TUNING", "Scale", "How the octave is divided: twelve equal steps, another number of them, pure intervals from one key, or a scale of your own stored in the instrument."},
    {"TUNING", "Stretch", "Widens the distance between keys, up to twice as far for each octave."},
    {"ROUNDING", "Rate", "How quickly a bent note is drawn to the nearest pitch of the scale. 0 leaves it free."},
    {"ROUNDING", "When", "Whether rounding works all the time, as the key is let go, or by how far the key is pressed."},
    {"ROUNDING", "At start", "Starts each note exactly on a pitch of the scale."},
    {"PEDAL #", "Moves", "What the pedal plugged into this socket moves: a knob, the volume, sustain or any controller."},
    {"PEDAL #", "From", "The value the pedal gives when it is up."},
    {"PEDAL #", "To", "The value the pedal gives when it is down. Lower than From turns it round."},
    {"OCTAVE PEDAL", "Shift", "How far a pedal set to Octave moves the keyboard."},
    {"OCTAVE PEDAL", "Works as", "SWITCH shifts while the pedal is down, TOGGLE at each press. INSTANT shifts the notes already held too."},
    {"NOTES SENT", "Bend range", "The bend range of whatever is played over MIDI from here. Set the other synth to the same. Above 96 it also bends channel 1."},
    {"NOTES SENT", "Y sends", "The controller that the second direction of touch is sent as over MIDI."},
    {"NOTES SENT", "Z sends", "How the depth of a key is sent over MIDI: pressure, MPE or a controller."},
    {"NOTES SENT", "Velocity", "What the speed of each MIDI note is: always 127, as played, or from formula V. NO NOTES sends only the movements."},
    {"NOTES SENT", "Program", "The program number sent over MIDI when this sound is chosen, to call up one on another synth."},
    {"KEYS PLAY", "Sound", "Whether the keys play the sound in this instrument."},
    {"KEYS PLAY", "MIDI out", "Whether the keys are sent out over MIDI."},
    {"KEYS PLAY", "CVC", "Whether the keys drive a control voltage converter."},
    {"MIDI IN PLAYS", "Sound", "Whether notes coming in over MIDI play the sound in this instrument."},
    {"MIDI IN PLAYS", "MIDI out", "Whether what comes in over MIDI is passed on."},
    {"MIDI IN PLAYS", "CVC", "Whether what comes in over MIDI drives a control voltage converter."},
    {"SPLIT", "Mode", "Shares the keyboard at one key: this sound on one side and MIDI on the other, or one side playing single notes."},
    {"SPLIT", "At", "The key where the two sides meet."},
    {"SURFACE", "Touch area", "Gives the keys up to this one to a touch area, which formulas can read. All the way down is none."},
    {"SURFACE", "Reversed", "Turns the keyboard round, high notes on the left."},
    {"NEXT PRESET KEEPS", "Surface", "Keeps the present keyboard settings when another preset is chosen."},
    {"NEXT PRESET KEEPS", "Pedals", "Keeps the present pedal settings when another preset is chosen."},
    {"NEXT PRESET KEEPS", "MIDI", "Keeps the present MIDI settings when another preset is chosen."},
    {"CONTROL VOLTAGES", "Range", "Which of the converter's voltage ranges is used."},
    {"CONTROL VOLTAGES", "Z squared", "Sends depth squared, which is gentler at a light touch."},
    {"CONTROL VOLTAGES", "Layer", "Sends the same note from every voice output at once."},
    {"CONTROL VOLTAGES", "Voices", "How many voices the converter plays."},
    {"BANK", "Shown", "Which of the three banks this page shows. The matrix has a group of columns for each."},
    {"BANK", "Type", "What this bank is: resonators, waves, recorded spectra, delays and more. Its columns in the matrix change with it."},
    {"BANK", "Modes", "How many resonators or overtones the bank has. Fewer leave more of the instrument for the rest."},
    {"BANK", "Spectra", "Which recorded instrument the bank's overtones come from. LIVE takes them from the sound going in."},
    {"BANK", "Analyses", "Which set of stored sounds the bank plays from: the instrument's own, or ten at a time of yours."},
    {"BANK", "Wave", "The wave every voice of the bank plays. LECAINE has five set overtones for an organ-like tone."},
    {"BANK", "Deflate", "How soon the instrument widens a resonance that is growing too loud, which brings it back under control."},
    {"BANK", "Headroom", "24 dB leaves room for the peaks below. Use it when they are raised, or they will distort."},
    {"DELAY MEMORY", "Longest", "The longest delay there is room for. Longer takes more of the instrument's memory."},
    {"DELAY MEMORY", "Smoothing", "Keeps a delay clean while its time moves. Off is brighter, and rougher as it moves."},
    {"GRAPHS", "1st moves", "What the first graph shapes: how loud each resonator is, or its pitch. GRAPHS is where it is drawn."},
    {"GRAPHS", "2nd moves", "What the second graph shapes: how loud each resonator is, how wide, or how long it rings."},
    {"COLUMNS", "# moves", "What this column of the bank moves in the matrix."},
    {"MODES", "Spacing", "How far apart the overtones are. 1 puts them in tune."},
    {"MODES", "Curved", "Pushes the higher overtones sharper and sharper, towards bells and metal."},
    {"MODES", "Width", "How wide each resonator is: near 0 it rings, wide is soft and breathy."},
    {"MODES", "Even / odd", "The balance between the even and the odd overtones. Odd alone is hollow."},
    {"FOCUS", "Centre", "The overtone the others are measured from: they fall away on both sides of it."},
    {"FOCUS", "Width spread", "Widens the resonators away from the centre, so those overtones die sooner."},
    {"FOCUS", "Noise spread", "Adds more noise to the overtones away from the centre."},
    {"FOCUS", "Phase spread", "Spreads the overtones' starting points, which softens the start of each note."},
    {"FOCUS", "Curved", "The same, growing faster the further from the centre."},
    {"FOCUS", "Level fall", "How much quieter the overtones are away from the centre."},
    {"FOCUS", "Falls per", "Whether Level fall counts each overtone or each octave."},
    {"PEAK #", "Frequency", "The pitch this peak lifts, whatever note is played, as a mouth or a body does."},
    {"PEAK #", "Width", "How much around that pitch is lifted with it."},
    {"PEAK #", "Level", "How much is lifted. 0.0, half way up, is no peak; raise Headroom to 24 dB with it."},
    {"SPRING", "Anchor", "How far the end of the spring is moved by the sound going in."},
    {"SPRING", "Strength", "How stiff the spring is: stiffer is higher."},
    {"SPRING", "Linearity", "How evenly the spring pulls. Uneven ones add overtones as they stretch."},
    {"WEIGHT", "Mass", "How heavy the weight is: heavier is lower and slower to move."},
    {"WEIGHT", "Gravity", "How hard the weight is pulled down."},
    {"CONTAINER", "Height", "How far the weight can go before it meets the wall."},
    {"CONTAINER", "Bounce", "How much the weight bounces back from the wall: more rattles for longer."},
    {"CONTAINER", "Padding", "How soft the wall is: more takes the edge off each knock."},
    {"FRICTION", "Viscosity", "How thick what the weight moves through is: thicker dies away sooner."},
    {"FRICTION", "V linearity", "How evenly that thickness slows the weight at different speeds."},
    {"FRICTION", "Slipping", "How readily the weight slips under a bow. This is what makes a bowed tone."},
    {"FRICTION", "Quit speed", "The speed above which the weight no longer sticks to the bow."},
    {"PITCH TRIM", "Note", "The key at which the pitch is corrected."},
    {"PITCH TRIM", "Cents", "How much the pitch is corrected there, to bring the weight into tune."},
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
    {"HAKEN", "MASTER", "What all the voices go through together: compressor, reverb or echo, equaliser and the last level."},
    {"HAKEN", "CONVOLVER", "Plays the sound through the ring of real objects, before or after the reverb."},
    {"HAKEN", "PLAYING", "The sound's six knobs, how many notes it plays, its tuning and the pedals."},
    {"HAKEN", "MIDI", "What is sent and played over MIDI, the keyboard split and control voltages."},
    {"HAKEN", "BANKS", "The settings of the three large banks: what they are, and what their columns in the matrix move."},
    {"HAKEN", "GRAPHS", "Three curves drawn by hand, for a BiqGraph bank and for formulas to read."},
    {"HAKEN", "PRESETS", "The instrument's presets to load and store, and the name, knob names and categories of this sound."},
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
    {NULL, "COPY", "Keeps what is here, for PASTE."},
    {NULL, "PASTE", "Puts what was copied here."},
    {NULL, "OPEN FORMULA", "Shows this cell's formula on the FORMULAS page."},
    {NULL, "CONNECTIONS", "Shows the part this column belongs to on the CONNECTIONS page, in words."},
    {NULL, "CHANGE...", "Makes this part something else: another oscillator, filter, bank or shape."},
    {NULL, "REMOVE", "Ends this connection."},
    {NULL, "EDIT", "Shows this formula on the FORMULAS page. A change reaches every place that uses it."},
    {NULL, "BACK", "Goes back up the list."},
    {NULL, "MORE", "Goes further down the list."},
    {NULL, "Editing PRIMARY|Editing SECONDARY", "Which of a formula's two sets of values the blue labels show. Blend moves the sound from the first to the second."},
    {NULL, "WATCH|WATCHING", "Shows what the formula comes to in the instrument as you play. Only for one that the matrix uses."},
    {NULL, "FLAT", "Sets every point to where the graph changes nothing."},
    {NULL, "SMOOTH", "Evens out the steps between neighbouring points. Press again for more."},
    {NULL, "MAIN GRAPH", "Draw with the mouse. The higher a point, the more there is of it."},
    {NULL, "OFFSET 1|OFFSET 2", "Draw with the mouse. It is added to the main graph, as far as the matrix asks."},
    {NULL, "USER", "Your own presets, in the instrument's eight banks of sixteen."},
    {NULL, "FACTORY", "The presets the instrument came with. They can be loaded, and not written over."},
    {NULL, "READ AGAIN", "Reads the names from the instrument again."},
    {NULL, "<|>", "Turns to the presets before or after these. The scroll wheel does too."},
    {NULL, "TYPE|KIND|CHARACTER|USES", "The categories this sound is found under. Choose one to add it, or again to take it away."},
    {NULL, "LOAD", "Plays the chosen preset. It takes the place of the sound being edited, which is lost unless it was stored or saved."},
    {NULL, "STORE HERE...", "Writes this sound into the instrument in place of the chosen preset. Asks first."},
    {NULL, "Copy formula from...", "Fills this formula from another, or its second set of values from its first."},
};

static const tSynthLibHelp kFields[] = {
    {"PRESETS", "Search", "Shows only the presets with this in their name."},
    {"PRESETS", "Name", "The sound's name, up to 20 letters. Click to type, Return to keep it, Escape to leave it."},
    {"PRESETS", "Author", "Who made the sound."},
    {"PRESETS", "i|ii|iii|iv|v|vi", "What this knob is called on the instrument and on PLAYING. The first word is what its small screen shows."},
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
    {NULL, "anchor", "Moves the end of the spring, which pulls the weight after it."},
    {NULL, "spring", "How stiff the spring is: stiffer is higher."},
    {NULL, "mass", "How heavy the weight is: heavier is lower."},
    {NULL, "gravity", "How hard the weight is pulled down."},
    {NULL, "height", "How far the weight can go before it meets the wall."},
    {NULL, "viscosity", "How quickly the movement dies away."},
    {NULL, "bounce", "How much the weight bounces back from the wall."},
    {NULL, "padding", "How soft the wall is."},
    {NULL, "slipping", "How readily the weight slips under a bow."},
    {NULL, "quit slipping", "The speed above which the weight no longer sticks."},
    {NULL, "spectrum stretch", "Moves the whole colour of the sound up or down, as a larger or smaller instrument has."},
    {NULL, "second place", "A second place in the recording, which the centre moves the sound towards."},
    {NULL, "pitch deviation", "Shifts every overtone a little from its own pitch."},
    {NULL, "how many partials", "How many overtones play, from one up to all of them."},
    {NULL, "noise below", "Overtones quieter than this turn to noise, for breath."},
    {NULL, "place in the sample", "Where in the recording the sound is taken from. Move it through to play the recording."},
    {NULL, "graph #*", "How far this graph shapes the resonators. GRAPHS is where it is drawn."},
    {NULL, "decay time", "How long the resonators ring."},
    {NULL, "where it is struck", "The place along the string or bar that is struck, which leaves some overtones out."},
    {NULL, "duty offset", "Makes each wave of the bank a little narrower than the one before."},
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
