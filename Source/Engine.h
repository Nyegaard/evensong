// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Eight singers and up to 72 throats. Notes go in; each throat is a pulse of the vocal folds and a breath of air going through a
// chain of resonances that move from sound to sound, the way a mouth does.
#include "Diction.h"
#include "Folds.h"
#include "Fx.h"
#include "Glottis.h"
#include "Movement.h"
#include "Params.h"
#include "People.h"
#include "Phones.h"
#include "Simd.h"
#include <atomic>
#include <cstdint>
#include <memory>

namespace ev
{
// what they sing: four verses, each with its own words and its own chant. Plain data, so it can be handed over in one go
struct Verse
{
    static constexpr int kMost = 128;
    std::array<Syllable, kMost> syllable {}; int count = 0; Lane lane;
};
using Songbook = std::array<Verse, kVerses>;

struct Clock { double bpm = 120, beat = 0; bool running = false; };

// what the window wants to know about each singer
struct Watch { std::atomic<float> level { 0 }, jaw { 0 }, tongue { 0 }, round { 0 }, hz { 0 }, hiss { 0 }, nose { 0 }; std::atomic<int> phone { NoPhone }; };

struct Dice
{
    std::uint32_t s = 0x9e3779b9u;
    std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float even() { return (float) (next() >> 8) * (1.f / 16777216.f); }           // 0 to 1
    float both() { return even() * 2.f - 1.f; }
    float bell() { return (even() + even() + even() + even() - 2.f) * 1.7320508f; }     // like a bell curve, width 1
};

class Engine
{
public:
    static constexpr int kThroats = 72, kBlock = 32, kParting = 4, kFormants = 24, kPlayers = kThroats / 4;
    static constexpr double kAhead = 0.32, kAheadChant = 0.126;       // seconds. Time enough for the "nd str" of "and strong"; a chant keeps its consonants short
    static constexpr double kTogether = 0.040, kTouching = 0.012, kWithDrum = 0.060;      // seconds: keys this close are one chord and one syllable, a key this soon after the last one let go is a slur, a drum this soon after a key came with it. The plugin around this one counts along with the same three

    Engine();
    void prepare (double hostRate);
    void adopt (const Songbook& b) { book = b; }                         // on the audio thread
    void noteOn (int note, float velocity); void noteOff (int note);
    void bend (float v) { steer (0, v); } void wheel (float v) { steer (1, v); } void press (float v) { steer (2, v); }
    void drum (int kind, float velocity);                                 // 0 kick, 1 snare, 2 anything else. Never sung, but they hear it
    void pedal (bool); void allOff (bool atOnce);
    void render (float* left, float* right, int n, const Values&, const Clock&);
    void switchVerse (int v) { verseKey = v; }                              // from the keys, until the knob is turned
    void whole();                                                          // everything after this is another sound: the old one lets go at once, and keys still held start again
    void rewind() { nextWord = 0; gestureAt = -1e9; }                    // the words start from the top. How long ago the last one was sung (keyAt) stays
    void jump (int word) { nextWord = std::max (0, word); gestureAt = -1e9; }     // the next key sings this one
    int latency() const { return (int) (kAhead * hostRate + 0.5); }
    void seed (std::uint32_t s) { dice.s = s | 1u; }

    // ---- the notes they sing, for other instruments: what the last render() started and stopped
    struct Note { int at = 0, channel = 0, note = 0; float vel = 0; };           // vel 0: it stops
    std::array<Note, 512> told; int toldCount = 0;

    // ---- for the window
    std::array<std::atomic<unsigned>, 3> hits {}; std::atomic<float> hitVel { 0 };
    std::array<Watch, kSingers> watch; std::atomic<int> wordNow { -1 }, stepNow { -1 }, verseNow { 0 }, throatsNow { 0 };
    std::atomic<float> loudness { 0 };

private:
    // what a mouth is doing, as a list of numbers that glide from one sound to the next
    enum Pose { Fm1, Fm2, Fm3, Fm4, Fm5, B1, B2, B3, NoseP, VoiceP, BreathP, HissP, MuffleP, Hf1, Hw1, Hg1, Hf2, Hw2, Hg2, Hf3, Hg3, kPose };
    enum Stage : unsigned char { Steady, Lean, Shut, Burst, Puff };        // Lean: still on the vowel, but the mouth is already on its way
    struct Seg { short phone; Stage stage; float seconds; bool last = false; float soft = 1; bool coda = false; };      // last: at the end of a syllable, where everything is softer. soft: how loud its bang and breath are. coda: it belongs to the word before
    static constexpr float kOpenSmooth = 0.06f;
    struct Throat
    {
        bool on = false, held = false, letGo = false, dying = false, chanted = false; int singer = 0, key = -1; std::uint32_t age = 0;
        float wait = 0;                                                     // seconds until it starts
        double at = 60, speed = 0, target = 60; float stepSize = 0, stepIs = 0, loud = 1, vel = 0.8f;     // pitch in semitones
        float vibAt = 0, vibAge = 0,
              off = 0; int round = 0;
        Movement move; float deep = 0, slide = 0.1f;                           // vibrato as it is now, how long a scoop takes
        Seg seg[24]; int segs = 0, now = 0; float left = 0, sung = 0; Syllable word;
        float pose[kPose] {}, mid[5][diction::kSteps] {}, goal[kPose] {}, tau[kPose] {}; float vowel[5] {}, vowelB[3] {}; int from = -1; float fromHeld = 0; bool fromEnglish = false;       // the vowel they are leaving, for its second half
        float rest[5] {}, turnIn = 0, newsIn = 0, ends = 1; double turnTo = 60; std::uint32_t struckWas = 0; float hissing = 0, spare = 0, spareTo = 0, rise = 0.001f; bool opened = false;      // rest: what is left of the way into the vowel. turnIn: seconds until the pitch goes to turnTo. newsIn: until other instruments hear of this syllable; before that, struckWas is what they know (0: nothing). ends: how much time there is for the end of the word
        float env = 0, envGoal = 1; bool starting = true, early = false, tucked = false, linked = false, closes = false, shuts = false; float top = 0, topTo = 0, topLow = 0; double endedAt = 1e9;      // tucked: the others are on the next word already. linked: sung before this syllable
        float ph = 0, inc = 0, amp = 1, ampTo = 1, jit = 1, av = 0, ah = 0, af = 0, tilt = 1, tz = 0, sigh = 0, under = 0, belowAt = 0, below = 0; float rd = 1; Dice dice;
        float gl = 0, gr = 0, gs = 0; int delayL = 0, delayR = 0; std::array<float, 32> past {}; int pastAt = 0; float air = 1, airZ = 0; float level = 0;
        float bodyWas = -99, f0 = 110;
        Way way; float dark = 0, dull = 0; float shelf = 0, shelfTo = 0, lower = 0, goneFor = 0; float open = 0, openIs = 0, o1 = 0, o2 = 0, oa1 = 0, oa2 = 0, oa3 = 0, om0 = 1, om1 = 0, om2 = 0; float shut = 0.3f, shutTo = 0.3f, ty = 0, aw = 0, mood = 0, apart = 1, asked = 0.5f, octave = 0;  float noseAt = -1, noseOver = 1; bool noseStill = false;             // the folds: see Folds.h
        std::uint32_t struck = 0; bool sharedOne = false, quick = false, scooping = false, ending = false; int chantId = 0, over = 0, formants = 5, evenAt = 0; float follows = 1, growl = 0; int leader = -1, lag = 0, idle = 0, seat = 0; std::uint32_t leadAge = 0; float fade = 1, fadeTo = 1, extra = 0, aside = 0, back = 0, gain = 1; bool begun = false, hurry = false; float share = -1; short saying = NoPhone; float tiltTo = 1, even = 1, evenTo = 1, glTo = 0, grTo = 0, gsTo = 0, panL = 1, panR = 1, overF = 0;
        Self self; struct Later { bool on = false, moves = false, sings = false, speaks = false; double pitch = 60; float in = 0, vel = 0, size = 0; Syllable word; } later;      // who this is, and what it is about to do
    };
    // what a throat did a moment ago, for the ones who sing along with it
    struct Moment { std::uint32_t age = 0; float pose[kPose] {}; double at = 60, target = 60; float vel = 0, env = 0, vibAge = 0, sung = 0, stepIs = 0, rise = 0; short phone = NoPhone; bool dying = false, scooping = false; float shelf = 0, open = 0; };
    static constexpr int kTape = 128;
    // the filters of four throats side by side
    struct alignas (16) Quad
    {
        F4 a[kFormants], b[kFormants], c[kFormants], da[kFormants], db[kFormants], dc[kFormants], y1[kFormants], y2[kFormants];
        F4 nz[3], dnz[3], np[3], x1, x2, n1, n2;                             // the nose: a dip and a hump
        F4 ha[2], hb[2], hc[2], hx1, hx2, hy1[2], hy2[2], hp, hpz1, hpz2, hg3, lo, loz1, loz2, pk[5], ps1, ps2;       // what the air hisses against
        bool moving = false;
        F4 own1, own2, ox1, ox2, oy1, oy2;                                   // whose voice it is
    };
    struct Held { int note = 0; float vel = 0; std::uint32_t order = 0, press = 0; };      // press: which time this key went down. An off ends only the press it belongs to
    struct Event { double at = 0; int kind = 0, note = 0, word = 0; float vel = 0; int move = 0, size = 0; bool fresh = true, slur = false, chant = false; int verse = 0; float way = 0; double put = 0; std::uint32_t press = 0; double own = -1; float wide = 0; };       // put: when it was asked for. own: in an off, when its own note begins. way: seconds from the vowel before, if they know. In an off: how much of the usual time there is for the end of the word. kind: 0 off, 1 on, 2 all off, 3 chant sings, 4 chant stops

    void control(); void tellOthers (int at); void synth (float* L, float* R, float* SL, float* SR, float* HL, float* HR, int n);
    void queue (Event); void release (int note); void happen (const Event&); void arrange(); void chant();
    void steer (int which, float to); void steerNow (int which, float to) { (which == 0 ? bendTo : which == 1 ? wheelTo : pressTo) = to; } bool rings() const; void bring (double until); int coming (double until) const;
    int pickWord (bool slur); int wordsHere() const { return book[(size_t) verse].count; } const Syllable& wordAt (int i, int v) const; const Syllable& wordAt (int i) const { return wordAt (i, verse); }
    int freeThroat(); bool roomFor (int more); void start (Throat&, int singer, int key, double pitch, const Syllable&, float vel, bool slides);
    int plan (Seg*, const Syllable&, const Syllable* before, bool glides, float sung) const; double lasts (const Seg*, int count) const; void turn (Throat&, double pitch, bool begun); void before (double vowelAt, double starts, float way); void joined (double at, double since); bool waiting (double since) const;
    void say (Throat&, const Syllable&, bool fromSilence); void finish (Throat&); void enter (Throat&); void aim (Throat&, const Seg&); void shape (Throat&, int seg); float early (const Throat&) const;
    double timeBefore (const Syllable& next, const Syllable* before) const;      // next.way counts
    double timeAfter (const Syllable&) const;
    double partOf (int singer, double note) const; double scaleMove (double note, int steps) const;
    void clearLane (int throat); void coefficients (Throat&, int index, bool jump);
    void answer (Throat&, bool moves, double pitch, bool sings, float vel); void land (Throat&); void together(); float behind (Throat&, const Throat& front);
    float touched (float vel) const { return 0.72f + (vel - 0.72f) * std::min (1.f, now[Touch] / 0.45f); } float eager (float vel) const { return 1.36f - 0.5f * std::min (1.f, touched (vel)); }      // hard notes open up sooner, and find them closer together
    void gather (int leader, bool late); void turn (Throat&); void movers();

    double hostRate = 48000, sr = 48000; int factor = 1, tick = 0; double time = 0; float dt = 1;
    Values want {}, now {}; Clock clock; bool first = true; Songbook book; int verse = 0;
    std::array<Throat, kThroats> throat; std::array<Quad, kPlayers> quad;
    std::array<Held, 32> keys; int keyCount = 0; bool pedalDown = false; std::uint32_t order = 0;
    std::array<Event, 256> events; int eventCount = 0;
    std::array<int, kSingers> shared {}; bool changed = false; double tidyAt = -1; std::array<bool, 128> freshKey {}; Syllable current; bool currentSlur = false, soon = false; bool chantOn = false; int chantMove = 0, chantSize = 0; float chantLoud = 1; bool freshChant = false;
    bool begun = false, leaving = false; int parting = 0;      // parting: blocks left of the old sound, held as it was while it fades
    int nextWord = 0, lastWord = 0, lastIn = 0, lastBeforeIn = 0; double gestureAt = -1e9, keyAt = -1e9, lastOff = -1e9; bool gestureSlur = false; int keysPlanned = 0;
    double chantFrom = 0, chantBeat = 0; long long chantStep = -1; int chantSung = 0; bool wasChanting = false, wasRunning = false; long long chantFirst = 0;
    struct Steer { double at = 0; int which = 0; float to = 0; }; std::array<Steer, 1024> steers; int steerAt = 0, steerCount = 0;      // sung ahead, a bend waits as long as the notes do
    std::array<double, kSingers> soonAt {}; std::array<bool, kSingers> soonIs {};      // one answer for all the notes of a chord
    float bendTo = 0, wheelTo = 0, pressTo = 0, bendNow = 0, wheelNow = 0, pressNow = 0;
    struct MoverState { double at = 0; float from = 0, to = 0, value = 0; long long round = -1; }; std::array<MoverState, kMovers> mover;
    std::vector<Moment> tape; int tapeAt = 0, peopleWere = 1; double stallTo = -1; bool stalled = false;
    struct Hit { double at = 0; int kind = 0; float vel = 0; }; std::array<Hit, 32> hit; int hitCount = 0; float duckIs = 0, duckTo = 0, duckHold = 0;
    std::uint32_t strike = 0; double strikeAt = -1e9; std::array<std::array<std::uint32_t, 128>, kSingers> sent {}, singing {}; std::array<std::array<float, 128>, kSingers> singingVel {}; int sentCount = 0;
    std::array<Habits, kSingers * 4> habits; std::array<Line, kSingers> line; Tread tread; const Habits& habitOf (const Throat& t) const { return habits[(size_t) (t.singer * 4 + t.seat)]; }      // who they are. Seat 0 is the one in front, 1 to 3 stand behind
    Dice dice; const Glottis& folds; Effects fx;
    Crowd crowd; Dice crowdDice; int listenAt = 0;
    std::vector<float> bufL, bufR, bufS, bufT, bufG, bufH; Doubler upL, upR, upL2, upR2; std::array<float, 8 * kBlock> spare {}; int spareAt = 0, spareCount = 0;
    std::array<bool, 128> down {}, sustained {}; std::array<std::uint32_t, 128> pressOf {}; std::array<float, 128> velOf {}; std::uint32_t presses = 0; std::array<Held, 32> again {}; int againCount = 0; std::array<double, 128> onDue {}, sungFrom {};      // sungFrom: a word sings a little of its vowel before it may end
    double gestureLead = 0; float gestureWay = 0.5f, gestureWide = 0; double gestureOn = -1; int lastBefore = 0; int chantId = 0, chantSerial = 0, verseWas = 0, verseKey = -1; bool joining = false, restartKeys = false; int handsWere = 0; Syllable lastSung;
    std::array<float, 5> ledNow { 700, 1200, 2500, 3400, 4300 }; std::array<float, kThroats> avTo {}, ahTo {}, afTo {}, awTo {};
    std::array<float, 4 * kBlock> laneIn {}, laneHiss {}, laneOut {}, laneTop {};
};
} // namespace ev
