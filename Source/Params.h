// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Everything you can turn, in one table: what it is called, how far it goes, and what it does in plain words.
#include <algorithm>
#include <array>
#include <cmath>

namespace ev
{
inline constexpr int kSingers = 8, kMovers = 3, kVerses = 4, kSteps = 16;

enum Show : unsigned char { Pct, Bip, Hz, Sec, Db, Cents, Semis, PerSec, Times, Whole, Choice, Switch };
enum Bend : unsigned char { Even, Log, Square };       // how the knob spreads its range

struct Def
{
    const char *id, *name; float lo, hi, def; Show show; Bend bend; const char* choices; const char* help;
};

enum Param
{
    Effort, Size, Breath, Growl, Ring, Nose, Overtone,
    MouthX, MouthY, Lead, Slur,
    VerseP, WordsOn, Diction, Ahead,
    Hands, People, Key, Scale,
    Vibrato, VibRate, VibDelay, Glide, Scoop, Loose, BendRange,
    Attack, Release, Touch,
    Chant, ChantRate, Swing, Gate, Restart,
    Grit, Squash, LowCut, Air, EchoMix, EchoTime, EchoBack, EchoTone, Space, Place, Decay, Shimmer, Wide, Volume,
    Mover0,
    kMoverParams = 4,
    Singer0 = Mover0 + kMovers * kMoverParams,
    kSingerParams = 9,
    Drums = Singer0 + kSingers * kSingerParams, Duck, MidiOut,      // new ones go here: the numbers above are in use
    Follow, Mute0, Solo0 = Mute0 + kSingers,
    Chest = Solo0 + kSingers,
    kParams,
    kWholes = Mover0
};
enum MoverParam { MShape, MRate, MTarget, MAmount };
enum SingerParam { SOn, SRole, SBody, STone, SLevel, SPan, SFar, SLate, SShake };
enum HandsMode { ShareChord, EveryoneEveryKey, OneLine };
enum WordsMode { EveryKey, AfterBreath, OnlyVowels };
enum RoleKind { TheNote, OctaveUp, OctaveDown, ThirdUp, FifthUp, SixthUp, ThirdDown, FourthDown, TwoDown, DroneKey, DroneFifth, kRoles };
enum DrumsMode { OnlyNod, KickSings, SnareToo, EveryDrum };
enum OutMode { NoNotes, WhatTheySing, ChannelEach };
enum ShapeKind { Sine, Triangle, RampUp, RampDown, SquareWave, Jumps, Wander, kShapes };

inline constexpr int moverParam (int m, int p) { return Mover0 + m * kMoverParams + p; }
inline constexpr int singerParam (int s, int p) { return Singer0 + s * kSingerParams + p; }

inline constexpr const char* kKeyNames = "C|C#|D|Eb|E|F|F#|G|Ab|A|Bb|B";
inline constexpr const char* kScaleNames = "Major|Minor|Dorian|Mixolydian|Phrygian|Harmonic minor|Lydian";
inline constexpr int kScaleSteps[7][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 2, 4, 6, 7, 9, 11 } };
inline constexpr double kEchoBeats[] = { 0.25, 1 / 3.0, 0.5, 0.75, 2 / 3.0, 1.0, 1.5, 2.0 };
inline constexpr double kChantBeats[] = { 1.0, 2 / 3.0, 0.5, 1 / 3.0, 0.25, 1 / 6.0, 0.125 };
inline constexpr double kMoverBeats[] = { 32, 16, 8, 4, 2, 1, 2 / 3.0, 0.5, 1 / 3.0, 0.25, 0.125 };
// what a mover can move
inline constexpr int kTargets[] = { -1, Effort, Size, Breath, Growl, Ring, Nose, Overtone, MouthX, MouthY, Lead, Vibrato, Loose, Grit, Squash, Air, EchoMix, Space, Shimmer, Wide, Volume };
inline constexpr int kTargetCount = (int) (sizeof (kTargets) / sizeof (kTargets[0]));

inline const std::array<Def, kParams>& defs()
{
    static const std::array<Def, kParams> all = []
    {
        std::array<Def, kParams> d {};
        const auto set = [&] (int i, Def x) { d[(size_t) i] = x; };
        // ---- the voice
        set (Effort,   { "effort", "Effort", 0, 1, 0.5f, Pct, Even, nullptr, "The big one. All the way down they whisper, in the middle they sing, at the top they shout. The mod wheel pushes it up too" });
        set (Size,     { "size", "Size", -12, 12, 0, Semis, Even, nullptr, "How big the throats are, without changing the note. Up: children and chipmunks. Down: giants" });
        set (Breath,   { "breath", "Breath", 0, 1, 0.22f, Pct, Even, nullptr, "Air that slips past the voice. A little sounds close and intimate" });
        set (Growl,    { "growl", "Growl", 0, 1, 0, Pct, Even, nullptr, "The folds stop agreeing with each other: a rasp first, then a growl an octave below" });
        set (Ring,     { "ring", "Opera", 0, 1, 0.12f, Pct, Even, nullptr, "The ring trained singers have around 3 kHz, the one that carries over an orchestra" });
        set (Nose,     { "nose", "Nose", 0, 1, 0, Pct, Even, nullptr, "Lets the sound out through the nose as well" });
        set (Overtone, { "overtone", "Overtone", 0, 1, 0, Pct, Even, nullptr, "Throat singing: the mouth picks out one single overtone and whistles it above the note. Left and right on the mouth chooses which one" });
        // ---- the mouth
        set (MouthX,   { "mouthx", "Tongue", 0, 1, 0.3f, Pct, Even, nullptr, "Tongue back (oo, oh, ah) or forward (ee, eh)" });
        set (MouthY,   { "mouthy", "Jaw", 0, 1, 0.75f, Pct, Even, nullptr, "Jaw closed (oo, ee) or open (ah)" });
        set (Lead,     { "lead", "Lead the mouth", 0, 1, 0, Pct, Even, nullptr, "0%: the words decide the vowel. 100%: you do, by dragging in the mouth. In between they meet halfway" });
        set (Slur,     { "slur", "Slur", 0, 1, 0.4f, Pct, Even, nullptr, "How lazily the mouth moves from one sound to the next. Low is crisp, high melts it all together" });
        // ---- the words
        set (VerseP,   { "verse", "Verse", 0, 3, 0, Choice, Even, "A|B|C|D", "Which words and which chant they sing. The four lowest C keys (C1 to D#1 in FL) switch it as well" });
        set (WordsOn,  { "wordson", "Next word", 0, 2, 0, Choice, Even, "On every key|After a breath|Never", "When they move on to the next syllable. After a breath: keys played without a gap stay on the same vowel" });
        set (Diction,  { "diction", "Diction", 0, 1.5f, 1, Pct, Even, nullptr, "How loud the consonants are. At 0% only vowels are left" });
        set (Ahead,    { "ahead", "Sing ahead", 0, 1, 0, Switch, Even, nullptr, "Real singers start the consonants early and give them time, so the vowel lands on the beat and the words flow. This does that, by telling the host to play everything 0.32 seconds early. Best for words in a song, not for playing live" });
        // ---- the choir
        set (Hands,    { "hands", "The choir", 0, 2, 0, Choice, Even, "Shares the chord|All of them on every key|One line", "Shares the chord: eight singers divide your notes and slide to the nearest one when the chord changes. All on every key: huge. One line: everybody sings your last note" });
        set (People,   { "people", "Behind each mask", 0, 3, 0, Choice, Even, "One singer|Two singers|Three singers|Four singers", "More people sharing each part. Every one of them is a voice of their own, a little behind, a little off and a little bigger or smaller, which is what makes a choir sound like a choir. Costs more of the processor" });
        set (Key,      { "key", "Key", 0, 11, 0, Choice, Even, kKeyNames, "Where the thirds, fifths and sixths of the singers get their notes from" });
        set (Scale,    { "scale", "Scale", 0, 6, 0, Choice, Even, kScaleNames, "Where the thirds, fifths and sixths of the singers get their notes from" });
        set (Vibrato,  { "vibrato", "Vibrato", 0, 1, 0.3f, Pct, Even, nullptr, "How far the note wavers. Every singer has their own" });
        set (VibRate,  { "vibrate", "Vibrato speed", 3, 8, 5.4f, PerSec, Even, nullptr, "How fast it wavers. Most singers are between 5 and 6 a second" });
        set (VibDelay, { "vibdelay", "Vibrato wait", 0, 2, 0.35f, Sec, Square, nullptr, "How long a note is held straight before the vibrato comes in" });
        set (Glide,    { "glide", "Glide", 0, 1, 0.09f, Sec, Square, nullptr, "How long a singer takes from one note to the next when you play without a gap" });
        set (Scoop,    { "scoop", "Scoop", 0, 1, 0.25f, Pct, Even, nullptr, "Notes start a little low and slide up into place" });
        set (Loose,    { "loose", "Loose", 0, 1, 0.35f, Pct, Even, nullptr, "How human they are: a bit early, a bit late, a bit flat. 0% is a machine" });
        set (BendRange,{ "bendrange", "Bend range", 0, 24, 2, Whole, Even, nullptr, "Semitones the pitch wheel reaches" });
        set (Attack,   { "attack", "Attack", 0.005f, 3, 0.03f, Sec, Log, nullptr, "How gently a note begins" });
        set (Release,  { "release", "Release", 0.02f, 4, 0.22f, Sec, Log, nullptr, "How long a note takes to die away after you let go" });
        set (Touch,    { "touch", "Touch", 0, 1, 0.45f, Pct, Even, nullptr, "How much playing harder makes them sing harder" });
        // ---- the chant
        set (Chant,    { "chant", "Chant", 0, 1, 0, Switch, Even, nullptr, "Hold a key or a chord and the steps below sing it in rhythm" });
        set (ChantRate,{ "chantrate", "Step", 0, 6, 2, Choice, Even, "1/4|1/4 triplet|1/8|1/8 triplet|1/16|1/16 triplet|1/32", "How long one step is" });
        set (Swing,    { "swing", "Swing", 0, 1, 0, Pct, Even, nullptr, "Every other step comes late" });
        set (Gate,     { "gate", "Gate", 0.05f, 1, 0.8f, Pct, Even, nullptr, "How much of a step is sung. Low gives chopped vocals" });
        set (Restart,  { "restart", "Words start over", 0, 2, 0, Choice, Even, "Every round|On a new key|Never", "Every round: the same word always lands on the same step" });
        // ---- the sound afterwards
        set (Grit,     { "grit", "Grit", 0, 1, 0, Pct, Even, nullptr, "Warmth first, then a blown microphone" });
        set (Squash,   { "squash", "Squash", 0, 1, 0.2f, Pct, Even, nullptr, "Lifts the quiet parts of bass, middle and treble separately. The glossy, right-in-your-face sound of modern vocals" });
        set (LowCut,   { "lowcut", "Low cut", 20, 1000, 60, Hz, Log, nullptr, "Takes the bottom away, to leave room for the bass" });
        set (Air,      { "air", "Air", -1, 1, 0.15f, Bip, Even, nullptr, "The very top: up for shine, down for an old radio in the next room" });
        set (EchoMix,  { "echomix", "Echo", 0, 1, 0, Pct, Even, nullptr, "Echoes that bounce from side to side, and duck out of the way while they sing" });
        set (EchoTime, { "echotime", "Echo time", 0, 7, 3, Choice, Even, "1/16|1/8 triplet|1/8|1/8 dotted|1/4 triplet|1/4|1/4 dotted|1/2", "In time with the song" });
        set (EchoBack, { "echoback", "Echoes", 0, 0.95f, 0.4f, Pct, Even, nullptr, "How many come back" });
        set (EchoTone, { "echotone", "Echo tone", 0, 1, 0.5f, Pct, Even, nullptr, "Dark echoes or bright ones" });
        set (Space,    { "space", "Space", 0, 1, 0.3f, Pct, Even, nullptr, "How much of the room you hear. Singers standing further away always get more of it" });
        set (Place,    { "place", "Place", 0, 5, 2, Choice, Even, "Booth|Living room|Chapel|Cathedral|Cistern|Nowhere", "Where they are standing" });
        set (Decay,    { "decay", "Tail", 0.25f, 4, 1, Times, Log, nullptr, "Longer or shorter than the place really is" });
        set (Shimmer,  { "shimmer", "Shimmer", 0, 1, 0, Pct, Even, nullptr, "The room answers an octave higher, again and again" });
        set (Wide,     { "wide", "Wide", 0, 1.5f, 1, Pct, Even, nullptr, "How far apart they stand" });
        set (Volume,   { "volume", "Volume", -36, 12, 0, Db, Even, nullptr, "How loud all of it is" });
        // ---- the movers
        static const char* const ids[kMovers][4] = { { "m1shape", "m1rate", "m1target", "m1amount" }, { "m2shape", "m2rate", "m2target", "m2amount" }, { "m3shape", "m3rate", "m3target", "m3amount" } };
        static const char* const targets = "Nothing|Effort|Size|Breath|Growl|Opera|Nose|Overtone|Tongue|Jaw|Lead the mouth|Vibrato|Loose|Grit|Squash|Air|Echo|Space|Shimmer|Wide|Volume";
        for (int m = 0; m < kMovers; ++m)
        {
            set (moverParam (m, MShape),  { ids[m][0], "Shape", 0, kShapes - 1, (float) (m == 2 ? (int) Wander : (int) Sine), Choice, Even, "Sine|Triangle|Ramp up|Ramp down|Square|Jumps|Wander", "How it moves" });
            set (moverParam (m, MRate),   { ids[m][1], "Speed", 0, 10, (float) (m == 0 ? 3 : m == 1 ? 7 : 1), Choice, Even, "8 bars|4 bars|2 bars|1 bar|1/2|1/4|1/4 triplet|1/8|1/8 triplet|1/16|1/32", "How long one round takes" });
            set (moverParam (m, MTarget), { ids[m][2], "Moves", 0, (float) (kTargetCount - 1), 0, Choice, Even, targets, "What it moves" });
            set (moverParam (m, MAmount), { ids[m][3], "Amount", -1, 1, 0, Bip, Even, nullptr, "How far, and which way first" });
        }
        // ---- other plugins
        set (Drums,    { "drumsin", "Drums in", 0, 3, 0, Choice, Even, "They nod along|Kicks sing|Kicks and snares sing|Every drum sings", "What drums on channel 16 or 10 do. They always nod; the others make held notes sing the next syllable on every hit. The chant keeps its own rhythm" });
        set (Duck,     { "duck", "Duck", 0, 1, 0, Pct, Even, nullptr, "How far the choir and its room get out of the way of every kick that comes in on channel 16 or 10" });
        set (MidiOut,  { "midiout", "MIDI out", 0, 2, 1, Choice, Even, "Nothing|What they sing|A channel each", "Sends the notes they really sing, with the parts and the chant in them, to another instrument. A channel each: singer 1 on channel 1, and so on" });
        // ---- the voice again
        set (Chest,    { "chest", "Chest", 0, 1, 0.5f, Pct, Even, nullptr, "Where the voice sits. Down: light and high, a head voice. Up: the women sing with a firm chest voice as well, and everybody has more body under the note" });
        // ---- the song. A project from before this existed opens with it off, a new one starts with it on
        set (Follow,   { "follow", "Follow song", 0, 1, 0, Switch, Even, nullptr, "They remember where in the song they sang what. Start in the middle or let a part go round, and they sing the words that belong there. Off: every start begins with the first word. Words start over: Never, on the Chant page, always runs on" });
        static const char* const muteIds[kSingers] = { "mute1", "mute2", "mute3", "mute4", "mute5", "mute6", "mute7", "mute8" };
        static const char* const soloIds[kSingers] = { "solo1", "solo2", "solo3", "solo4", "solo5", "solo6", "solo7", "solo8" };
        for (int s = 0; s < kSingers; ++s)
        {
            set (Mute0 + s, { muteIds[s], "Mute", 0, 1, 0, Switch, Even, nullptr, "Silent at once, also in the middle of a note. The others don't notice: nobody takes over the part" });
            set (Solo0 + s, { soloIds[s], "Solo", 0, 1, 0, Switch, Even, nullptr, "Only this one, and whoever else has Solo on. The rest go quiet at once, and go on singing where you can't hear it" });
        }
        // ---- the singers
        static char names[kSingers][kSingerParams][12];
        static const char* const what[kSingerParams] = { "on", "role", "body", "tone", "level", "pan", "far", "late", "shake" };
        static const float body[kSingers] = { -1.8f, -1.0f, -0.2f, 0.4f, 1.8f, 2.3f, 3.0f, 3.6f }, pan[kSingers] = { 0.42f, 0.14f, -0.20f, -0.50f, 0.68f, 0.30f, -0.34f, -0.72f }, far[kSingers] = { 0.42f, 0.46f, 0.44f, 0.40f, 0.22f, 0.16f, 0.18f, 0.24f }, tone[kSingers] = { 0.05f, 0, 0.1f, -0.1f, 0, 0.1f, -0.05f, 0.05f };
        for (int s = 0; s < kSingers; ++s)
        {
            for (int p = 0; p < kSingerParams; ++p) { char* c = names[s][p]; c[0] = 's'; c[1] = (char) ('1' + s); int i = 0; for (; what[p][i]; ++i) c[2 + i] = what[p][i]; c[2 + i] = 0; }
            const auto at = [&] (int p, Def x) { x.id = names[s][p]; set (singerParam (s, p), x); };
            at (SOn,    { "", "Sings", 0, 1, 1, Switch, Even, nullptr, "Whether this one sings at all" });
            at (SRole,  { "", "Part", 0, kRoles - 1, 0, Choice, Even, "The note|Octave up|Octave down|Third above|Fifth above|Sixth above|Third below|Fourth below|Two octaves down|Holds the key note|Holds the fifth", "Which note this one sings when you play one. Thirds and sixths follow the key and the scale" });
            at (SBody,  { "", "Body", -9, 9, body[s], Semis, Even, nullptr, "How big this one is. Around -2 is a bass, 0 a tenor, +2 an alto, +3 a soprano, +6 a child" });
            at (STone,  { "", "Nature", -1, 1, tone[s], Bip, Even, nullptr, "Shy on the left, loud-mouthed on the right" });
            at (SLevel, { "", "Level", -24, 6, 0, Db, Even, nullptr, "How loud this one is" });
            at (SPan,   { "", "Left/right", -1, 1, pan[s], Bip, Even, nullptr, "Where this one stands. You can drag the mask as well" });
            at (SFar,   { "", "Distance", 0, 1, far[s], Pct, Even, nullptr, "Close to the microphone, or far back in the room. You can drag the mask as well" });
            at (SLate,  { "", "Late", 0, 1, 0, Sec, Square, nullptr, "Comes in after the others" });
            at (SShake, { "", "Vibrato", 0, 2, 1, Pct, Even, nullptr, "More or less vibrato than the others" });
        }
        return d;
    }();
    return all;
}

inline float toTurn (const Def& d, float v)
{
    v = std::clamp (v, d.lo, d.hi); const float t = (v - d.lo) / (d.hi - d.lo);
    return d.bend == Log ? std::log (v / d.lo) / std::log (d.hi / d.lo) : d.bend == Square ? std::sqrt (t) : t;
}
inline float fromTurn (const Def& d, float t)
{
    t = std::clamp (t, 0.f, 1.f); float v = d.bend == Log ? d.lo * std::pow (d.hi / d.lo, t) : d.lo + (d.hi - d.lo) * (d.bend == Square ? t * t : t);
    if (d.show == Whole || d.show == Choice || d.show == Switch) v = std::round (v);
    return std::clamp (v, d.lo, d.hi);
}

using Values = std::array<float, kParams>;
inline Values plainValues() { Values v {}; for (int i = 0; i < kParams; ++i) v[(size_t) i] = defs()[(size_t) i].def; return v; }

// ---- the steps of a chant
enum StepKind : unsigned char { Rest, Sing, Hold };
struct Step
{
    unsigned char kind = Rest, times = 1; signed char move = 0, size = 0;       // times: said again within the step. move: in steps of the scale. size: of the throats, semitones
    float loud = 0.8f;
    bool operator== (const Step& o) const { return kind == o.kind && times == o.times && move == o.move && size == o.size && std::abs (loud - o.loud) < 0.002f; }
};
struct Lane
{
    std::array<Step, kSteps> step {}; int length = kSteps;
    bool operator== (const Lane&) const = default;
};
} // namespace ev
