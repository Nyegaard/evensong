// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Patch.h"
#include "Record.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>

namespace ev
{
inline const juce::StringArray kPhraseNames { "What fits", "Slow chords", "Short chords", "A tune", "Bass line", "One long chord", "One long note", "Carol of the bells", "Sanctus" };
juce::String inWords (const Def&, float value);               // "1.2 kHz", "1/8", "+7 st"
float fromWords (const Def&, const juce::String&);
juce::StringArray choicesOf (const Def&);
}

class EvensongProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    EvensongProcessor();
    ~EvensongProcessor() override;
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Evensong"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override; int getCurrentProgram() override { return current; } void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override; void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    ev::Engine& engine() { return *player; }

    // ---- the sound. Everything here is for the message thread
    class Dial;
    Dial* dial (int param) const { return dials[(size_t) param]; }
    float value (int param) const { return values[(size_t) param].load(); }
    ev::Patch patch() const;
    void edit (const std::function<void (ev::Patch&)>&, bool undoable = true);      // words, lanes, or several knobs at once
    void replace (const ev::Patch&, const juce::String& madeAs);                    // another sound altogether
    const ev::Words& words (int verse) const { return verses[(size_t) verse]; }
    const std::vector<ev::Syllable>& syllables (int verse) const { return read[(size_t) verse]; }
    const std::vector<ev::Token>& tokens (int verse) const { return cut[(size_t) verse]; }      // which word each syllable belongs to
    const std::vector<ev::OwnWord>& own() const { return said; } const std::vector<ev::Mark>& marked() const { return marks; }
    unsigned changes() const { return edited; }                                     // goes up when words, lanes or marks change
    bool heard (int singer) const;                                                  // on, not silenced, and not outshone by a solo

    // ---- the words in the song
    void keep (bool k) { keepWords = k; touched = true; triggerAsyncUpdate(); } bool keepWords = false;                                                         // another sound leaves the words alone. Saved with the project
    bool soundOnly = false;                                                         // while a preset of yours is being opened: what belongs to the song stays
    void teach (const juce::String& word, const juce::String& sound, bool english, bool trying = false, bool undoable = true);     // trying: only here, and not written down. how a word is said from now on, here and in every new project. No sound: the ordinary way again
    void hear (int word, int many) { hearMany = juce::jlimit (1, 24, many); hearFrom = word; }      // sings them, if nobody is singing
    std::vector<ev::Where> places (int verse) const; unsigned placeChanges() const { return placeEdition; } void forgetPlaces();
    struct Spot { double beat = 0, bar = 4; bool known = false, runs = false; }; Spot spot() const { return { songBeat.load(), songBar.load(), songKnown.load(), songRuns.load() }; }      // where the song is now
    static juce::File wordBook(); static inline juce::File elsewhere;                // elsewhere: for the tests, which keep out of your folders

    // ---- to take along into the song
    struct File { juce::String name; ev::Take take; double rate = 44100, bpm = 0, beats = 0; };
    ev::Session lastSung() const; juce::String soundName() const;
    static juce::StringArray write (const std::vector<ev::Take>&, const ev::Session&, int kind, const juce::String& name); static juce::File draggedFolder();

    // ---- playing without a piano roll (never saved, never in an export)
    std::atomic<bool> playOn { false }, panicRequest { false }; std::atomic<int> phrase { ev::Fits }, jumpTo { -1 };
    juce::MidiKeyboardState keys;
    struct Lamp { std::atomic<int> count { 0 }, last { -1 }; }; Lamp notesIn, drumsIn, notesOut;      // for the little lights

    // ---- undo
    void pushUndo();
    bool undo() { return stepBack (undos, redos); }
    bool redo() { return stepBack (redos, undos); }
    bool canUndo() const { return ! undos.empty(); }
    bool canRedo() const { return ! redos.empty(); }
    bool holdUndo = false;

    void conjure(); void rhythm (int verse); void jump (int word) { jumpTo = word; }
    void seed (std::uint32_t s) { dice.s = s | 1u; }
    juce::String about() const;
    juce::String userPresetName;

private:
    struct Snapshot { ev::Patch patch; int program = 0; juce::String user, made; int play = 0; };
    Snapshot snapshot() const { return { patch(), current, userPresetName, madeAs, fits.load() }; }
    void restore (const Snapshot&);
    bool stepBack (std::vector<Snapshot>& from, std::vector<Snapshot>& to);
    void install (const ev::Patch&, bool whole);
    void handleAsyncUpdate() override;
    juce::MidiBuffer coming, going; void event (const juce::MidiMessage&);
    ev::Patch mine (ev::Patch) const;                 // another sound, with what belongs to you and to the song left as it was
    void remember (ev::Patch&, const ev::Patch* before) const; void readBook();

    // ---- the audio side: which syllable comes next, and where in the song we are
    bool follows() const { return kept[ev::Follow] > 0.5f && kept[ev::Restart] < 1.5f; } void locate (bool starts); bool belongs (int& nth, int& verse); void cue (int verse, int nth, bool byKey, unsigned char kind); void settled(); int gesture (bool drum); void noteIn (int note, float velocity); void turnTo (int verse); void played (int kind, int note, float value, int nth = -1); void hearIt (int n); double cueAt (int i) const { return cues[(size_t) i].beat - (kept[ev::Chant] > 0.5f ? 0 : 0.025 * song.bpm / 60); } double seconds() const { return (double) ticks / sr; }
    ev::Clock song; juce::int64 ticks = 0; double expect = 0, since = 0, gestureAt = -1e9, lastOff = -1e9; int nth = 0, verseIs = 0, verseKnob = 0, settle = 0, patience = 0, keysDown = 0, waits = 0, oneStep = 32; bool byKey = false, jumpAfter = false, skipped = false; unsigned char nextKind = ev::Where::Begins; std::array<bool, 128> isDown {}; std::array<int, ev::kVerses> counts { 1, 1, 1, 1 };
    struct Waiting { int note; float vel; }; std::array<Waiting, 32> waiting {};      // keys that came together with a new verse: they wait a millisecond until it is there
    std::array<ev::Mark, ev::kMarks> cues {}, nextCues {}; int cueCount = 0, nextCueCount = 0, cued = 0; unsigned cueEdition = 1, cueSeen = 0; std::vector<ev::Mark> marksNow;
    mutable juce::SpinLock placeLock; std::unique_ptr<ev::Places> learnt { std::make_unique<ev::Places>() };
    std::atomic<double> songBeat { 0 }, songBar { 4 }, songBpm { 120 }; std::atomic<unsigned> placeEdition { 1 }; std::atomic<bool> songKnown { false }, songRuns { false };
    std::atomic<int> hearFrom { -1 }, hearMany { 1 }; int hearLeft = 0, hearIn = 0, hearWas = 0; bool hearing = false, hearOn = false;
    static constexpr unsigned kLog = 4096; std::vector<ev::Played> log { std::vector<ev::Played> (kLog) }; std::atomic<unsigned> logged { 0 }; std::atomic<double> nowAt { 0 }; std::atomic<int> lastPhrase { -1 };
    std::vector<ev::OwnWord> remembered;
    void playPhrase (juce::MidiBuffer&, int n, double bpm);

    std::unique_ptr<ev::Engine> player; juce::CriticalSection tableLock; std::vector<Dial*> dials;
    std::array<std::atomic<float>, ev::kParams> values {}; std::array<ev::Words, ev::kVerses> verses; std::array<std::vector<ev::Syllable>, ev::kVerses> read; std::array<std::vector<ev::Token>, ev::kVerses> cut; std::vector<ev::OwnWord> said; std::vector<ev::Mark> marks;
    // the audio side takes new words when nobody is writing, else it goes on with what it had
    juce::SpinLock handOver; std::unique_ptr<ev::Songbook> nextBook { std::make_unique<ev::Songbook>() }; bool nextWhole = false; unsigned bookEdition = 1, bookSeen = 0; ev::Values kept = ev::plainValues();
    bool opening = false; std::atomic<bool> touched { false };
    std::vector<Snapshot> undos, redos; ev::Dice dice; int current = 0; std::atomic<int> fits { ev::SlowChords }; juce::String madeAs; unsigned edited = 0; double sr = 44100;
    double playBeat = 0, lastBeat = 0; bool wasPlaying = false, wasRunning = false; struct Sounding { int note; double until; }; std::vector<Sounding> phraseNotes; int phraseSeen = 0;
    friend class Dial;
};

// one setting the host can move. Real numbers, not 0 to 1
class EvensongProcessor::Dial : public juce::AudioProcessorParameterWithID
{
public:
    Dial (EvensongProcessor&, int which);
    const ev::Def& def() const { return ev::defs()[(size_t) which]; } int number() const { return which; }
    float real() const { return proc.values[(size_t) which].load(); }
    void put (float real);                                             // as if by hand: the host hears of it
    void begin(); void end();                                          // around a movement of the hand

    float getValue() const override { return ev::toTurn (def(), real()); } void setValue (float) override; float getDefaultValue() const override { return ev::toTurn (def(), def().def); }
    int getNumSteps() const override; bool isDiscrete() const override { return def().show >= ev::Whole; }
    juce::String getLabel() const override { return {}; } juce::String getText (float v, int) const override { return ev::inWords (def(), ev::fromTurn (def(), v)); } float getValueForText (const juce::String& t) const override { return ev::toTurn (def(), ev::fromWords (def(), t)); }
    juce::String getCurrentValueAsText() const override { return ev::inWords (def(), real()); }

private:
    EvensongProcessor& proc; int which;
};
