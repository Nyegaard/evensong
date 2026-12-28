// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Render.h"
#include "MidiDrag.h"
#include "Ui.h"
#include <future>
#include <mutex>

namespace evui
{
using News = std::function<void (const juce::String&)>;
int oneLine (juce::Component&, std::vector<std::unique_ptr<Dial>>&, EvensongProcessor&, std::initializer_list<int> params, juce::Colour);

// The choir itself. The graphics card draws it; this knows where everybody stands, and lets you push them around
class Stage : public juce::Component
{
public:
    explicit Stage (EvensongProcessor&);
    void tick (double seconds); bool take (ev::Frame&);                 // take: on the drawing thread. False: nothing new
    void paint (juce::Graphics&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void (int)> onChoose; int chosen = -1; juce::String pointed() const; juce::Point<float> mouthOf (int singer) const;
private:
    struct Body { float level = 0, jaw = 0, wide = 0.4f, hiss = 0, yaw = 0, pitch = 0, eyes = 0, look = 0, lookY = 0, nextLook = 0, blink = 0, show = 0; float x = 0, y = 0, size = 0.4f; juce::String note; };
    enum { Nobody, Name, SoloKey, MuteKey }; juce::Rectangle<float> pill (int singer) const; juce::String pillText (int singer) const; int onPill (juce::Point<float>, int& singer) const; void hush (int singer, bool solo); int key = Nobody;
    int find (juce::Point<float>) const; float aspect() const { return (float) juce::jmax (1, getWidth()) / (float) juce::jmax (1, getHeight()); }
    EvensongProcessor& proc; std::array<Body, ev::kSingers> body; ev::Frame made; std::mutex lock; bool fresh = false; double clock = 0; float near2 = 0; int hot = -1, held = -1, mostly = 0; bool moved = false; juce::Point<float> mouse { -1, -1 }, grab; ev::Dice dice; juce::String labels; juce::uint32 wheeled = 0; std::array<unsigned, 3> heard {}; double kickAt = -9, snareAt = -9; float kickVel = 0, snareVel = 0; bool listening = false;
};

// A small card in the middle of the window that asks for one line
class Slip : public juce::Component
{
public:
    struct Question { juce::String title, about, text, hear, other; std::function<juce::String (const juce::String&)> under; std::function<void (const juce::String&)> onHear, onDone; std::function<void()> onOther, onCancel; };
    Slip(); void ask (Question); void close (bool take); void paint (juce::Graphics&) override; void resized() override; void mouseDown (const juce::MouseEvent& e) override { if (! card().contains (e.getPosition())) close (false); } juce::TextEditor box;
private:
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (juce::jmin (560, getWidth() - 40), 236); } Question q; juce::TextButton hear, other, done { "Done" }, cancel { "Cancel" }; juce::String below;
};

// What they sing: type it, and see it cut into syllables
class WordsPanel : public juce::Component, public Synced
{
public:
    WordsPanel (EvensongProcessor&, News); void paint (juce::Graphics&) override; void resized() override; void sync() override; int verse() const;
    juce::TextEditor box; std::function<void (int)> onVerse; std::function<void (Slip::Question)> onAsk; void askWord (int syllable); void askBar (int syllable); void mark (int syllable, double beat); static juce::String barName (double beat, double bar); static double barAt (const juce::String&, double bar);
private:
    struct Tiles : juce::Component, juce::SettableTooltipClient { explicit Tiles (WordsPanel& o) : owner (o) {} void paint (juce::Graphics&) override; void resized() override { lay(); } void lay(); void menu (int syllable); void look(); void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; WordsPanel& owner; std::vector<juce::Rectangle<float>> at; std::vector<juce::String> flag; std::vector<bool> mine; float scroll = 0, high = 0; int now = -1, hot = -1; };
    void typed(); EvensongProcessor& proc; News news; Tabs verses; juce::TextButton how { "English" }, ideas { "Ideas" }, keep { "Keep words" }; fam::HostMenu<juce::TextButton> follow; Tiles tiles; unsigned seen = 0, seenPlaces = 0; double seenBar = 4; int shownVerse = -1; juce::uint32 lastTyped = 0; bool mine = false; float glow = 0;
};

// The mouth: where the tongue is, how far the jaw is open, and which vowel that makes
class MouthPad : public juce::Component, public Synced, public juce::SettableTooltipClient
{
public:
    explicit MouthPad (EvensongProcessor&); void paint (juce::Graphics&) override; void resized() override { field = {}; } void sync() override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> pad() const { return getLocalBounds().toFloat().reduced (10.f).withTrimmedTop (16.f); } juce::Point<float> place (float x, float y) const { const auto r = pad(); return { r.getX() + x * r.getWidth(), r.getY() + y * r.getHeight() }; } void move (const juce::MouseEvent&);
    EvensongProcessor& proc; juce::Image field; std::array<juce::Point<float>, ev::kSingers> dot {}; std::array<float, ev::kSingers> glow {}; bool held = false, borrowed = false; float leadWas = 0; juce::String shown;
};

// The chant: sixteen steps
class Steps : public juce::Component, public Synced, public juce::SettableTooltipClient
{
public:
    Steps (EvensongProcessor&, std::function<int()> verse); void paint (juce::Graphics&) override; void sync() override; void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; juce::String pointed() const;
private:
    enum Row { Notes, Loud, Again, Throat, Outside }; Row rowAt (float y) const; int stepAt (float x) const; juce::Rectangle<float> cell (int step, Row) const; void change (const std::function<void (ev::Step&)>&, int step); void menu (int step);
    EvensongProcessor& proc; std::function<int()> verse; unsigned seen = 0; int seenVerse = -1, now = -1, hot = -1, from = -1, last = -1; Row row = Outside; ev::Step was; bool dragged = false, paintHold = false; juce::uint32 wheeled = 0;
};

struct Page : juce::Component, Synced { std::vector<std::unique_ptr<Dial>> dials; void sync() override { if (isVisible()) for (auto& d : dials) d->sync(); } };
struct VoicePage : Page { explicit VoicePage (EvensongProcessor&); void paint (juce::Graphics&) override; void resized() override; };
struct ChoirPage : Page { explicit ChoirPage (EvensongProcessor&); void resized() override; };
struct SoundPage : Page { explicit SoundPage (EvensongProcessor&); void paint (juce::Graphics&) override; void resized() override; std::array<juce::Rectangle<int>, 4> group; };

// Drums in, notes out
class MidiPage : public Page { public: explicit MidiPage (EvensongProcessor&); void resized() override; void paint (juce::Graphics&) override; private: juce::Rectangle<int> said; };
struct ChantPage : Page { ChantPage (EvensongProcessor&, std::function<int()> verse, News); void resized() override; void sync() override; EvensongProcessor& proc; std::function<int()> verse; Steps steps; juce::TextButton dice { "New rhythm" }, clear { "Clear" }; juce::ComboBox length; };
struct MoverPage : Page { explicit MoverPage (EvensongProcessor&); void paint (juce::Graphics&) override; void resized() override; void sync() override; EvensongProcessor& proc; std::array<juce::Rectangle<int>, ev::kMovers> card, wave; juce::String seen; };
struct SingerPage : Page
{
    SingerPage (EvensongProcessor&, News); void paint (juce::Graphics&) override; void resized() override; void mouseDown (const juce::MouseEvent&) override; void sync() override; void show (int singer); void stacks();
    EvensongProcessor& proc; News news; std::function<void (int)> onChoose; int singer = 0; std::array<juce::Rectangle<int>, ev::kSingers> chip; juce::TextButton stack { "Stacks" }, same { "Same for all" }; juce::String seen;
};

// Sings the last passage once more, where you can't hear it, as soon as the mouse comes near. By the time you drag it, it is usually there
class Encore
{
public:
    struct Song { ev::Session session; std::vector<ev::Take> takes; std::vector<ev::Sung> notes; };
    explicit Encore (EvensongProcessor& p) : proc (p) {} ~Encore() { stop = true; if (job.valid()) job.wait(); }
    void begin (int kind); bool ready (int milliseconds = 0); const Song& get();
private:
    EvensongProcessor& proc; ev::Halt stop { false }; std::future<Song> job; Song song; std::uint64_t made = 0;
};
class AudioDrag : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    AudioDrag (EvensongProcessor&, Encore&, News); int what() const { return kind; } void choose (int); juce::StringArray files();      // what is dragged, written down now. Nothing: it is silent
    void paint (juce::Graphics&) override; void mouseEnter (const juce::MouseEvent&) override { encore.begin (kind); repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); } void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
private:
    void menu(); void tell (const juce::String& s, int ticks) { message = s; flash = ticks; startTimerHz (30); repaint(); } void timerCallback() override; EvensongProcessor& proc; Encore& encore; News news; int kind = ev::WithItsRoom, flash = 0; bool dragging = false, waiting = false; juce::String message; std::uint64_t writtenFor = 0; juce::StringArray written;
};
struct NoteDrag : MidiDrag { NoteDrag (EvensongProcessor&, Encore&, AudioDrag&); void mouseEnter (const juce::MouseEvent&) override { encore.begin (kind()); repaint(); } int kind() const { return audio.what() == ev::EachAlone ? (int) ev::WithItsRoom : audio.what(); } Encore& encore; AudioDrag& audio; };

struct HelpOverlay : juce::Component { void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override { setVisible (false); } };
} // namespace evui
