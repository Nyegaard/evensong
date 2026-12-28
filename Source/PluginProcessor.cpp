// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace ev;

// ------------------------------------------------------------------ numbers in words
namespace ev
{
juce::StringArray choicesOf (const Def& d) { return juce::StringArray::fromTokens (d.choices == nullptr ? "" : d.choices, "|", ""); }
juce::String inWords (const Def& d, float v)
{
    const auto num = [] (double x, int places) { return places == 0 ? juce::String (juce::roundToInt (x)) : juce::String (x, places); }; const auto plus = [] (float x, const juce::String& s) { return (x > 0 ? "+" : "") + s; };
    switch (d.show)
    {
        case Pct: case Bip: return plus (d.show == Bip && juce::roundToInt (v * 100) > 0 ? 1.f : 0.f, juce::String (juce::roundToInt (v * 100)) + "%");
        case Hz: return v >= 1000 ? num (v / 1000, 2) + " kHz" : num (v, 0) + " Hz";
        case Sec: return v < 1 ? num (v * 1000, v < 0.01f ? 1 : 0) + " ms" : num (v, 2) + " s";
        case Db: return plus (v > 0.04f ? 1.f : 0.f, num (v, 1) + " dB"); case Cents: return plus (v, num (v, 0) + " cents");
        case Semis: return plus (v > 0.04f ? 1.f : 0.f, num (v, 1)) + " st"; case PerSec: return num (v, 1) + " /s"; case Times: return "x " + num (v, 2);
        case Whole: return juce::String (juce::roundToInt (v)) + (d.hi > 20 ? " st" : "");
        case Choice: { const auto c = choicesOf (d); return c[juce::jlimit (0, juce::jmax (0, c.size() - 1), juce::roundToInt (v))]; }
        case Switch: return v > 0.5f ? "On" : "Off"; default: return num (v, 2);
    }
}
float fromWords (const Def& d, const juce::String& text)
{
    const auto t = text.trim().toLowerCase(); if (d.show == Choice) { const auto c = choicesOf (d); for (int i = 0; i < c.size(); ++i) if (c[i].toLowerCase() == t) return (float) i; } if (d.show == Switch) return t.startsWith ("on") || t.getFloatValue() > 0.5f ? 1.f : 0.f;
    float v = t.retainCharacters ("0123456789.,-").replaceCharacter (',', '.').getFloatValue(); switch (d.show) { case Pct: case Bip: v /= 100; break; case Hz: if (t.contains ("k")) v *= 1000; break; case Sec: if (t.contains ("ms")) v /= 1000; break; default: break; } return juce::jlimit (d.lo, d.hi, v);
}
}

// ------------------------------------------------------------------ one setting
using Dial = EvensongProcessor::Dial;
static juce::String nameOf (int i)
{
    const juce::String n (defs()[(size_t) i].name); if (i >= Mute0) return "Singer " + juce::String ((i - Mute0) % kSingers + 1) + ": " + n; if (i >= Drums) return n; if (i >= Singer0) return "Singer " + juce::String ((i - Singer0) / kSingerParams + 1) + ": " + n; if (i >= Mover0) return "Mover " + juce::String ((i - Mover0) / kMoverParams + 1) + ": " + n; return n;
}
Dial::Dial (EvensongProcessor& p, int w) : AudioProcessorParameterWithID (juce::ParameterID { defs()[(size_t) w].id, 1 }, nameOf (w)), proc (p), which (w) {}
void Dial::setValue (float v) { if (std::abs (v - getValue()) > 1e-6f) { proc.values[(size_t) which] = fromTurn (def(), v); if (which == Ahead) proc.triggerAsyncUpdate(); } }      // an echo of what is already there changes nothing
int Dial::getNumSteps() const { return def().show >= Whole ? juce::roundToInt (def().hi - def().lo) + 1 : AudioProcessorParameter::getNumSteps(); }
void Dial::put (float v) { const float to = juce::jlimit (0.f, 1.f, toTurn (def(), v)); if (std::abs (to - getValue()) > 1e-7f) setValueNotifyingHost (to); }
void Dial::begin() { if (! proc.holdUndo) proc.pushUndo(); beginChangeGesture(); }
void Dial::end() { endChangeGesture(); }

// ------------------------------------------------------------------ the instrument
static constexpr double kHair = 0.001;       // seconds. The engine's clock goes in steps of 32 samples and this one sample by sample: where the two could disagree, this one has decided first
EvensongProcessor::EvensongProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), player (std::make_unique<Engine>())
{
    phraseNotes.reserve (64); undos.reserve (64); marksNow.reserve (kMarks); readBook(); dice.s = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u; player->seed ((std::uint32_t) juce::Random::getSystemRandom().nextInt());
    for (int i = 0; i < kParams; ++i) { values[(size_t) i] = defs()[(size_t) i].def; auto* d = new Dial (*this, i); dials.push_back (d); addParameter (d); }
    values[Follow] = 1; holdUndo = opening = true; setCurrentProgram (0); holdUndo = opening = false; undos.clear();
}
EvensongProcessor::~EvensongProcessor() { cancelPendingUpdate(); }

void EvensongProcessor::prepareToPlay (double rate, int)
{
    const juce::ScopedLock l (tableLock); const juce::SpinLock::ScopedLockType h (handOver); sr = rate; coming.ensureSize (8192); going.ensureSize (8192); player->prepare (rate); player->adopt (*nextBook); bookSeen = bookEdition; nextWhole = false; for (size_t i = 0; i < kParams; ++i) kept[i] = values[i].load(); quieten (kept); for (size_t v = 0; v < kVerses; ++v) counts[v] = juce::jmax (1, (*nextBook)[v].count); phraseNotes.clear(); wasPlaying = wasRunning = hearing = hearOn = jumpAfter = false; settle = waits = keysDown = hearLeft = 0; isDown.fill (false); gestureAt = lastOff = -1e9; oneStep = Engine::kBlock * (rate > 130000 ? 4 : rate > 65000 ? 2 : 1); lastPhrase = -1; setLatencySamples (value (Ahead) > 0.5f ? player->latency() : 0);
}

// ------------------------------------------------------------------ audio
static bool isDrum (const juce::MidiMessage& m) { return m.getChannel() == 10 || m.getChannel() == 16; }      // the family's channels: 10 a whole kit, 16 kick and snare
static bool isVerseKey (const juce::MidiMessage& m) { return m.isNoteOn() && ! isDrum (m) && m.getNoteNumber() >= 12 && m.getNoteNumber() < 12 + kVerses; }
void EvensongProcessor::event (const juce::MidiMessage& m)
{
    auto& e = *player;
    if (isDrum (m))
    {
        if (! m.isNoteOn()) return; const int n = m.getNoteNumber(), kind = n == 35 || n == 36 ? 0 : n >= 37 && n <= 40 ? 1 : 2; if (kind < (int) kept[Drums] && keysDown > 0 && seconds() - gestureAt >= Engine::kWithDrum + kHair) gesture (true); e.drum (kind, m.getFloatVelocity()); played (Played::Drum, kind, m.getFloatVelocity()); drumsIn.last = n; ++drumsIn.count; return;
    }
    if (m.isNoteOn()) { if (! isVerseKey (m)) noteIn (m.getNoteNumber(), m.getFloatVelocity()); }      // a verse key has turned the page already, before the other keys of its moment
    else if (m.isNoteOff())
    {
        const int n = m.getNoteNumber(); for (int i = 0; i < waits; ++i) if (waiting[(size_t) i].note == n) { for (; i + 1 < waits; ++i) waiting[(size_t) i] = waiting[(size_t) i + 1]; --waits; return; }
        if (isDown[(size_t) n]) { isDown[(size_t) n] = false; --keysDown; played (Played::Off, n, 0); } lastOff = seconds(); e.noteOff (n);
    }
    else if (m.isPitchWheel()) { const float v = (float) (m.getPitchWheelValue() - 8192) / 8192.f; e.bend (v); played (Played::BendTo, 0, v); }
    else if (m.isChannelPressure()) { const float v = (float) m.getChannelPressureValue() / 127.f; e.press (v); played (Played::PressTo, 0, v); }
    else if (m.isAftertouch()) { const float v = (float) m.getAfterTouchValue() / 127.f; e.press (v); played (Played::PressTo, 0, v); }
    else if (m.isAllSoundOff() || m.isAllNotesOff()) { e.allOff (m.isAllSoundOff()); for (int n = 0; n < 128; ++n) if (isDown[(size_t) n]) played (Played::Off, n, 0); isDown.fill (false); keysDown = waits = 0; }
    else if (m.isControllerOfType (1)) { const float v = (float) m.getControllerValue() / 127.f; e.wheel (v); played (Played::WheelTo, 0, v); }
    else if (m.isControllerOfType (64)) { e.pedal (m.getControllerValue() >= 64); played (Played::PedalTo, 0, m.getControllerValue() >= 64 ? 1.f : 0.f); }
}

// ------------------------------------------------------------------ which syllable comes next
void EvensongProcessor::played (int kind, int note, float v, int began)      // written down for whoever wants to drag it into the song
{
    if (hearing) return; const auto i = logged.load (std::memory_order_relaxed); auto& p = log[i % kLog]; p.at = seconds(); p.beat = song.beat; p.value = v; p.bpm = (float) song.bpm; p.nth = began; p.note = (short) note; p.kind = (unsigned char) kind; p.verse = (signed char) verseIs; p.running = song.running; logged.store (i + 1, std::memory_order_release);
}
void EvensongProcessor::noteIn (int n, float v)
{
    if (settle > 0 && waits < (int) waiting.size()) { waiting[(size_t) waits++] = { n, v }; return; } if (int w = 0, verse = 0; seconds() - gestureAt >= Engine::kTogether - kHair && belongs (w, verse)) { if (verse != verseIs) { cue (verse, w, true, 0); skipped = true; waiting[(size_t) waits++] = { n, v }; return; } nth = w; } const int began = gesture (false); player->noteOn (n, v); if (! isDown[(size_t) n]) { isDown[(size_t) n] = true; ++keysDown; } played (Played::On, n, v, began);
}
// Keys that come together are one syllable. This counts along with the engine, by the same rules, so it knows which one falls here in the song. With Follow song on it also has the say
int EvensongProcessor::gesture (bool drum)
{
    const double t = seconds(); if (kept[Chant] > 0.5f || t - gestureAt < Engine::kTogether - kHair) return -1; const bool slur = ! drum && (int) kept[WordsOn] == AfterBreath && (keysDown > 0 || t - lastOff < Engine::kTouching); gestureAt = t; if ((int) kept[WordsOn] == OnlyVowels) return -1;
    const int now = slur ? juce::jmax (0, nth - 1) : nth; if (! slur) { ++nth; if (follows()) player->jump (now % counts[(size_t) verseIs]); }
    if (song.running && ! hearing) { Where w; w.beat = song.beat; w.nth = now; w.verse = (signed char) verseIs; w.kind = (unsigned char) ((slur ? Where::Slurred : 0) | (byKey ? Where::ByKey : 0) | nextKind); nextKind = 0; if (const juce::SpinLock::ScopedTryLockType l (placeLock); l.isLocked()) { learnt->sung (skipped ? song.beat - Places::kSame : since, w); ++placeEdition; } skipped = false; since = song.beat + Places::kSame; } return slur ? -1 : now;
}
// Four notes or more that they know from here have not come: a pattern was muted, or was only just switched on. Then the words of this moment are right, and not the count. One note less or more is you, writing: then the count is right
bool EvensongProcessor::belongs (int& w, int& verse)
{
    if (! song.running || hearing || ! follows() || kept[Chant] > 0.5f || (int) kept[WordsOn] == OnlyVowels) return false; const juce::SpinLock::ScopedTryLockType l (placeLock); if (! l.isLocked()) return false; const int i = learnt->from (song.beat - 0.03), a = learnt->from (since); if (i >= learnt->count || learnt->place[(size_t) i].beat > song.beat + 0.03 || i - a < 4) return false;
    const auto& p = learnt->place[(size_t) i]; const bool slur = (int) kept[WordsOn] == AfterBreath && (keysDown > 0 || seconds() - lastOff < Engine::kTouching); skipped = true; w = juce::jmax (0, p.nth + (slur ? 1 : 0)); verse = (p.kind & Where::ByKey) != 0 ? p.verse : verseIs; nextKind |= (unsigned char) (p.kind & (Where::Begins | Where::ByMark)); return true;
}
void EvensongProcessor::cue (int verse, int n, bool key, unsigned char kind)      // the next key sings this one. A new verse takes the engine a moment to turn to, and keys wait for it
{
    nth = juce::jmax (0, n); byKey = key; nextKind = kind; gestureAt = -1e9; if (verse != verseIs) { verseIs = verse; player->switchVerse (verse); settle = oneStep; patience = 12; jumpAfter = true; } else if (settle > 0) jumpAfter = true; else player->jump (nth % counts[(size_t) verseIs]);
}
void EvensongProcessor::settled()
{
    if (player->verseNow.load() != verseIs && patience-- > 0) { settle = oneStep; return; } if (std::exchange (jumpAfter, false)) player->jump (nth % counts[(size_t) verseIs]); const int n = std::exchange (waits, 0); for (int i = 0; i < n; ++i) noteIn (waiting[(size_t) i].note, waiting[(size_t) i].vel);
}
void EvensongProcessor::turnTo (int verse) { if (verse != verseIs) cue (verse, 0, true, Where::Begins); else { byKey = true; player->switchVerse (verse); } }
void EvensongProcessor::locate (bool starts)      // the song starts, comes round, or jumps: which words belong here?
{
    int at = -1, verse = verseKnob; bool key = false; unsigned char kind = Where::Begins; cued = 0; while (cued < cueCount && cueAt (cued) <= song.beat + 1e-6) ++cued; since = song.beat - Places::kSame; skipped = false;
    if (follows()) if (const juce::SpinLock::ScopedTryLockType l (placeLock); l.isLocked()) { learnt->recount (marksNow); if (const int i = learnt->from (song.beat - 0.02); i < learnt->count) { const auto& w = learnt->place[(size_t) i]; at = juce::jmax (0, w.nth); key = (w.kind & Where::ByKey) != 0; if (key) verse = w.verse; kind = (unsigned char) (w.kind & (Where::Begins | Where::ByMark)); } else if (i > 0) { const auto& w = learnt->place[(size_t) i - 1]; at = w.nth + 1; key = (w.kind & Where::ByKey) != 0; if (key) verse = w.verse; kind = 0; } }      // past everything they know: on from the last of it
    if (at < 0 && cued > 0) { const auto& m = cues[(size_t) cued - 1]; at = m.word; verse = m.verse; key = true; kind = Where::Begins | Where::ByMark; }
    if (at >= 0) cue (verse, at, key, kind); else if (starts && (follows() || cueCount > 0) && verseIs != verseKnob) cue (verseKnob, 0, false, Where::Begins); else if (starts && kept[Restart] < 1.5f) { player->rewind(); nth = 0; nextKind = Where::Begins; }      // nobody has sung here yet: from the top
}
void EvensongProcessor::hearIt (int n)      // a word by itself, because somebody wants to know how it sounds
{
    if (const int h = hearFrom.exchange (-1); h >= 0 && ! song.running && ! wasPlaying && (hearing || keysDown == 0)) { if (hearOn) coming.addEvent (juce::MidiMessage::noteOff (1, 57), 0); if (! hearing) hearWas = nth; hearing = true; hearOn = false; hearLeft = hearMany; hearIn = 2 * oneStep; cue (verseKnob, h, false, Where::Begins); }
    if (! hearing) return; int at = hearIn; while (at < n) { if (hearOn) { coming.addEvent (juce::MidiMessage::noteOff (1, 57), at); hearOn = false; at += (int) ((hearLeft > 0 ? 0.05 : 0.6) * sr); } else if (hearLeft > 0) { coming.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), at); hearOn = true; --hearLeft; at += (int) (0.42 * sr); } else { hearing = false; cue (verseIs, hearWas, byKey, Where::Begins); return; } } hearIn = at - n;
    kept[Chant] = 0; kept[WordsOn] = 0; kept[MidiOut] = 0;
}

void EvensongProcessor::playPhrase (juce::MidiBuffer& out, int n, double bpm)
{
    int which = phrase.load(); if (which == Fits) which = fits.load(); const bool on = playOn.load() && ! isNonRealtime(); if (! on && ! wasPlaying) return;
    if (! on || which != phraseSeen || ! wasPlaying) { for (const auto& s : phraseNotes) out.addEvent (juce::MidiMessage::noteOff (1, s.note), 0); phraseNotes.clear(); playBeat = 0; phraseSeen = which; if (on) { player->rewind(); nth = 0; nextKind = Where::Begins; } } wasPlaying = on; if (! on) return;
    const double per = bpm / 60.0 / sr, end = playBeat + n * per; const auto place = [&] (double beat) { return juce::jlimit (0, n - 1, (int) ((beat - playBeat) / per)); };
    for (size_t i = 0; i < phraseNotes.size();) if (phraseNotes[i].until < end) { out.addEvent (juce::MidiMessage::noteOff (1, phraseNotes[i].note), place (phraseNotes[i].until)); phraseNotes.erase (phraseNotes.begin() + (long) i); } else ++i;
    const double turn = phraseBeats (which); for (const auto& x : phraseOf (which)) { const double round = std::floor ((playBeat - x.at) / turn + 0.999999999) * turn + x.at; if (round < end && phraseNotes.size() < 60) { out.addEvent (juce::MidiMessage::noteOn (1, x.note, x.vel), place (round)); phraseNotes.push_back ({ x.note, round + x.len }); lastPhrase = which; } }
    playBeat = end;
}

void EvensongProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int n = buffer.getNumSamples(); if (n == 0 || buffer.getNumChannels() < 2) { midi.clear(); return; } bool whole = false, moved = false, knows = false; song = {};
    if (const juce::SpinLock::ScopedTryLockType l (handOver); l.isLocked())
    {
        if (bookSeen != bookEdition) { bookSeen = bookEdition; player->adopt (*nextBook); whole = std::exchange (nextWhole, false); for (size_t v = 0; v < kVerses; ++v) counts[v] = juce::jmax (1, (*nextBook)[v].count); } for (size_t i = 0; i < kParams; ++i) kept[i] = values[i].load (std::memory_order_relaxed); quieten (kept);
        if (cueSeen != cueEdition) { cueSeen = cueEdition; cues = nextCues; cueCount = nextCueCount; marksNow.assign (cues.begin(), cues.begin() + cueCount); moved = true; }
    }
    if (const int knob = juce::jlimit (0, kVerses - 1, (int) kept[VerseP]); knob != verseKnob) { verseKnob = knob; byKey = false; if (knob != verseIs) { verseIs = knob; nth = 0; nextKind = Where::Begins; } }
    if (whole) { player->whole(); verseIs = verseKnob; byKey = false; nth = keysDown > 0 && kept[Chant] < 0.5f ? 1 : 0; nextKind = Where::Begins; } if (const int j = jumpTo.exchange (-1); j >= 0) cue (verseIs, j, byKey, Where::Begins);
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) { if (auto b = pos->getBpm()) song.bpm = juce::jlimit (20.0, 900.0, *b); if (auto t = pos->getTimeSignature()) songBar = juce::jlimit (1.0, 16.0, 4.0 * t->numerator / juce::jmax (1, t->denominator)); if (auto q = pos->getPpqPosition()) { song.beat = *q; song.running = pos->getIsPlaying(); knows = true; } }
    const double per = song.bpm / 60.0 / sr; songBeat = song.beat; songBpm = song.bpm; songKnown = knows; songRuns = song.running; const bool starts = song.running && (! wasRunning || song.beat < lastBeat - 0.05), leaps = song.running && ! starts && song.beat > expect + 0.05;
    if (starts || leaps) locate (starts); else if (moved) { cued = 0; while (cued < cueCount && cueAt (cued) <= song.beat) ++cued; } if (starts || leaps || song.running != wasRunning) played (Played::Cut, 0, 0); wasRunning = song.running; lastBeat = song.beat; expect = song.beat + n * per;      // the song starts, or comes round again: so do the words
    coming.clear(); going.clear(); for (const auto x : midi) { const auto m = x.getMessage(); if (isDrum (m)) continue; coming.addEvent (m, x.samplePosition); if (m.isNoteOn()) { notesIn.last = m.getNoteNumber(); ++notesIn.count; } }
    keys.processNextMidiBuffer (coming, 0, n, true); for (const auto x : coming) if (const auto m = x.getMessage(); m.isNoteOn() && ! isVerseKey (m)) lastPhrase = -1; playPhrase (coming, n, song.bpm); hearIt (n); for (const auto x : midi) if (const auto m = x.getMessage(); isDrum (m)) coming.addEvent (m, x.samplePosition);      // drums after the keys of the same moment, and not on the keyboard
    if (panicRequest.exchange (false)) { player->allOff (true); keys.allNotesOff (0); isDown.fill (false); keysDown = waits = 0; }
    float* L = buffer.getWritePointer (0); float* R = buffer.getWritePointer (1); int done = 0, moment = -1; for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    const auto sing = [&] (int many) { player->render (L + done, R + done, many, kept, song); for (int i = 0; i < player->toldCount; ++i) { const auto& o = player->told[(size_t) i]; const int at = juce::jlimit (0, n - 1, done + o.at); if (o.vel > 0) { going.addEvent (juce::MidiMessage::noteOn (o.channel + 1, o.note, o.vel), at); notesOut.last = o.note; ++notesOut.count; } else going.addEvent (juce::MidiMessage::noteOff (o.channel + 1, o.note), at); } done += many; ticks += many; song.beat += many * per; };
    const auto due = [&] { while (song.running && cued < cueCount && cueAt (cued) <= song.beat + 0.5 * per) { const auto m = cues[(size_t) cued++]; cue (m.verse, m.word, true, Where::Begins | Where::ByMark); } };
    const auto upTo = [&] (int to) { due(); while (done < to) { int many = to - done; if (settle > 0) many = juce::jmin (many, settle); if (song.running && cued < cueCount) many = juce::jmin (many, juce::jmax (1, (int) std::ceil (juce::jmin (1e6, (cueAt (cued) - song.beat) / per)))); sing (many); if (settle > 0 && (settle -= many) <= 0) { settle = 0; settled(); } due(); } };
    for (auto it = coming.begin(); it != coming.end(); ++it)
    {
        const auto x = *it; const int at = juce::jlimit (0, n, x.samplePosition); upTo (at); if (at != moment) { moment = at; for (auto k = it; k != coming.end() && juce::jlimit (0, n, (*k).samplePosition) == at; ++k) if (const auto m = (*k).getMessage(); isVerseKey (m)) turnTo (m.getNoteNumber() - 12); } event (x.getMessage());
    }
    upTo (n); nowAt = seconds(); midi.clear(); midi.addEvents (going, 0, n, 0);
}
double EvensongProcessor::getTailLengthSeconds() const
{
    const double room = value (Space) > 0.005f ? juce::jmin (45.0, kPlaces[(size_t) juce::jlimit (0, 5, juce::roundToInt (value (ev::Place)))].seconds * value (Decay) * 1.3) : 0.0, echoes = value (EchoMix) > 0.005f ? juce::jmin (30.0, kEchoBeats[(size_t) juce::jlimit (0, 7, juce::roundToInt (value (EchoTime)))] * 60 / songBpm.load() * std::log (0.001) / std::log (juce::jlimit (0.05, 0.95, (double) value (EchoBack)))) : 0.0; return 0.5 + value (Release) + room + echoes;
}

// ------------------------------------------------------------------ what you take along
bool EvensongProcessor::heard (int s) const { Values v {}; for (size_t i = Singer0; i < kParams; ++i) v[i] = values[i].load (std::memory_order_relaxed); return ev::heard (v, s); }
juce::String EvensongProcessor::soundName() const { return userPresetName.isNotEmpty() ? userPresetName : madeAs.isNotEmpty() ? juce::String ("Conjured") : juce::String (presets()[(size_t) juce::jlimit (0, (int) presets().size() - 1, current)].name); }
Session EvensongProcessor::lastSung() const
{
    Session s; const int which = lastPhrase.load(); if (which < 0) { const unsigned end = logged.load (std::memory_order_acquire), many = juce::jmin (end, kLog - 512u); std::vector<Played> v; v.reserve (many); for (unsigned i = end - many; i != end; ++i) v.push_back (log[i % kLog]); s = sessionFrom (std::move (v), nowAt.load(), songBar.load()); }
    if (s.events.empty()) s = sessionOf (which >= 0 ? which : fits.load(), songBpm.load()); s.patch = patch(); s.rate = juce::jlimit (44100.0, 96000.0, sr); return s;
}
juce::File EvensongProcessor::draggedFolder() { return (elsewhere != juce::File() ? elsewhere : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Portamancer family")).getChildFile ("Evensong sounds").getChildFile ("Dragged"); }
juce::StringArray EvensongProcessor::write (const std::vector<Take>& takes, const Session& s, int kind, const juce::String& name)
{
    juce::StringArray made; const auto folder = draggedFolder(); if (takes.empty() || ! folder.createDirectory()) return made; juce::WavAudioFormat wav; const juce::String tempo = " " + juce::String (s.bpm, s.bpm == std::round (s.bpm) ? 0 : 1) + " BPM";
    for (const auto& t : takes)
    {
        if (t.peak() < 1e-4f) continue; const auto file = folder.getChildFile (juce::File::createLegalFileName (name + (t.singer >= 0 ? " singer " + juce::String (t.singer + 1) : kind == AsLoop ? juce::String (" loop") : juce::String()) + tempo).trim() + ".wav").getNonexistentSibling (true); auto out = file.createOutputStream(); if (out == nullptr) continue; juce::StringPairArray notes;      // a loop tells its tempo to whoever reads it
        if (kind == AsLoop && s.beats == std::floor (s.beats)) { using W = juce::WavAudioFormat; notes.set (W::acidBeats, juce::String (juce::roundToInt (s.beats))); notes.set (W::acidNumerator, "4"); notes.set (W::acidDenominator, "4"); notes.set (W::acidTempo, juce::String (s.bpm, 4)); }
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (out.get(), s.rate, 2, 24, notes, 0)); if (w == nullptr) continue; out.release(); const float* both[] = { t.l.data(), t.r.data() }; if (w->writeFromFloatArrays (both, 2, (int) t.l.size())) made.add (file.getFullPathName());
    }
    return made;
}

// ------------------------------------------------------------------ the sound
Patch EvensongProcessor::patch() const { const juce::ScopedLock l (tableLock); Patch p; for (size_t i = 0; i < kParams; ++i) p.v[i] = values[i].load(); p.verse = verses; p.said = said; p.marks = marks; return p; }
void EvensongProcessor::install (const Patch& p, bool whole)
{
    const juce::ScopedLock l (tableLock); std::vector<float> was; for (auto* d : dials) was.push_back (d->getValue()); const bool sung = whole || ! (p.verse == verses) || ! (p.said == said), marked = ! (p.marks == marks); auto book = sung ? std::make_unique<Songbook> (songbook (p)) : nullptr;
    { const juce::SpinLock::ScopedLockType h (handOver); for (size_t i = 0; i < kParams; ++i) values[i] = juce::jlimit (defs()[i].lo, defs()[i].hi, std::isfinite (p.v[i]) ? p.v[i] : defs()[i].def); if (sung) { std::swap (nextBook, book); nextWhole = nextWhole || whole; ++bookEdition; } if (marked) { nextCueCount = juce::jmin (kMarks, (int) p.marks.size()); std::copy_n (p.marks.begin(), nextCueCount, nextCues.begin()); ++cueEdition; } }
    if (marked) { marks = p.marks; { const juce::SpinLock::ScopedLockType h (placeLock); learnt->recount (marks); } ++placeEdition; ++edited; }
    if (sung) { verses = p.verse; said = p.said; for (size_t v = 0; v < kVerses; ++v) { cut[v].clear(); read[v] = readWords (verses[v].text, verses[v].english, said, &cut[v]); if ((int) read[v].size() > Verse::kMost) read[v].resize (Verse::kMost); } ++edited; }
    for (size_t i = 0; i < dials.size(); ++i) if (const float v = dials[i]->getValue(); std::abs (v - was[i]) > 1e-6f) dials[i]->sendValueChangedMessageToListeners (v); if (! opening) touched = true; triggerAsyncUpdate();
}
void EvensongProcessor::handleAsyncUpdate() { const int late = value (Ahead) > 0.5f ? player->latency() : 0; if (late != getLatencySamples()) setLatencySamples (late); if (touched.exchange (false)) updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
void EvensongProcessor::edit (const std::function<void (Patch&)>& f, bool undoable) { const juce::ScopedLock l (tableLock); auto p = patch(); const auto was = p; f (p); if (p == was) return; tidy (p.marks); if (! (p.verse == was.verse)) remember (p, &was); if (undoable && ! holdUndo) pushUndo(); install (p, false); }
void EvensongProcessor::replace (const Patch& p, const juce::String& made) { const juce::ScopedLock l (tableLock); if (! holdUndo) pushUndo(); madeAs = made; userPresetName.clear(); install (p, true); }

// ------------------------------------------------------------------ presets, undo, saving
static constexpr int kOfTheSong[] = { Ahead, Drums, Duck, MidiOut, Follow };      // these belong to the song, not to the sound
Patch EvensongProcessor::mine (Patch p) const
{
    for (int k : kOfTheSong) p.v[(size_t) k] = value (k); p.marks = marks; if (keepWords) for (size_t v = 0; v < kVerses; ++v) { p.verse[v].text = verses[v].text; p.verse[v].english = verses[v].english; } auto theirs = std::exchange (p.said, said); for (auto& t : theirs) if (saidOf (p.said, t.word) == nullptr) p.said.push_back (std::move (t)); remember (p, nullptr); return p;
}
// ---- words said your way, kept for every project
static juce::File configFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    f = f.getChildFile ("Application Support");
   #endif
    return f.getChildFile ("Portamancer family");
}
juce::File EvensongProcessor::wordBook() { return (elsewhere != juce::File() ? elsewhere : configFolder()).getChildFile ("Evensong words.txt"); }
void EvensongProcessor::readBook()
{
    remembered.clear(); const auto f = wordBook(); if (! f.existsAsFile() || f.getSize() > 1000000) return; juce::StringArray lines; f.readLines (lines); for (const auto& l : lines) { const auto part = juce::StringArray::fromTokens (l, "\t", ""); if (part.size() < 3 || remembered.size() >= 5000) continue; const auto w = plainWord (part[0].toStdString()); if (! w.empty() && saidOf (remembered, w) == nullptr) remembered.push_back ({ w, part[2].trim().toStdString(), part[1] != "spelled" }); }
}
void EvensongProcessor::teach (const juce::String& word, const juce::String& sound, bool english, bool trying, bool undoable)
{
    const auto w = plainWord (word.toStdString()); const auto way = sound.replaceCharacters ("\t\r\n", "   ").trim().substring (0, 200).toStdString(); if (w.empty()) return; const auto put = [&] (std::vector<OwnWord>& v) { std::erase_if (v, [&w] (const OwnWord& x) { return x.word == w; }); if (! way.empty()) v.push_back ({ w, way, english }); };
    edit ([&] (Patch& p) { if (const auto* is = saidOf (p.said, w); is != nullptr && is->sound == way && is->english == english) return; put (p.said); }, undoable); if (trying) return; readBook(); put (remembered); juce::String all; for (const auto& r : remembered) all << juce::String::fromUTF8 (r.word.c_str()) << "\t" << (r.english ? "english" : "spelled") << "\t" << juce::String::fromUTF8 (r.sound.c_str()) << "\n"; if (const auto f = wordBook(); f.getParentDirectory().createDirectory()) f.replaceWithText (all);
}
void EvensongProcessor::remember (Patch& p, const Patch* before) const      // words that are new here, but not new to you
{
    if (remembered.empty()) return; const auto in = [] (const Patch& q) { std::vector<std::string> all; for (const auto& v : q.verse) { std::vector<Token> t; readWords (v.text, v.english, {}, &t); for (const auto& x : t) all.push_back (plainWord (x.word)); } std::sort (all.begin(), all.end()); return all; };
    const auto now = in (p), was = before != nullptr ? in (*before) : std::vector<std::string>(); for (const auto& r : remembered) if (std::binary_search (now.begin(), now.end(), r.word) && ! std::binary_search (was.begin(), was.end(), r.word) && saidOf (p.said, r.word) == nullptr) p.said.push_back (r);
}
// ---- where they sang what
std::vector<Where> EvensongProcessor::places (int verse) const { std::vector<Where> v; v.reserve (Places::kMost); const juce::SpinLock::ScopedLockType l (placeLock); for (int i = 0; i < learnt->count; ++i) if (const auto& w = learnt->place[(size_t) i]; w.verse == verse) v.push_back (w); return v; }
void EvensongProcessor::forgetPlaces() { { const juce::SpinLock::ScopedLockType l (placeLock); learnt->count = 0; } ++placeEdition; touched = true; triggerAsyncUpdate(); }

int EvensongProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String EvensongProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String(); }
void EvensongProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return; const juce::ScopedLock l (tableLock); if (! holdUndo) pushUndo(); const bool was = holdUndo; holdUndo = true; current = i; auto p = mine (presetPatch (i)); fits = presets()[(size_t) i].play; replace (p, {}); holdUndo = was;
}
juce::String EvensongProcessor::about() const { return madeAs.isNotEmpty() ? madeAs : userPresetName.isNotEmpty() ? "Your own: " + userPresetName : juce::String::fromUTF8 (presets()[(size_t) juce::jlimit (0, (int) presets().size() - 1, current)].about); }
void EvensongProcessor::restore (const Snapshot& s) { const juce::ScopedLock l (tableLock); const bool whole = s.program != current || s.user != userPresetName || s.made != madeAs; current = s.program; userPresetName = s.user; madeAs = s.made; fits = s.play; install (s.patch, whole); }
static bool alike (const Patch& a, const Patch& b) { if (! (a.verse == b.verse && a.said == b.said && a.marks == b.marks)) return false; for (size_t i = 0; i < kParams; ++i) if (std::abs (a.v[i] - b.v[i]) > 1e-4f * std::max (0.01f, std::abs (a.v[i]))) return false; return true; }      // the host rounds what it sends back; that isn't a change
void EvensongProcessor::pushUndo() { auto s = snapshot(); if (! undos.empty() && alike (undos.back().patch, s.patch)) return; undos.push_back (std::move (s)); if (undos.size() > 80) undos.erase (undos.begin()); redos.clear(); }
bool EvensongProcessor::stepBack (std::vector<Snapshot>& from, std::vector<Snapshot>& to) { const auto now = snapshot(); while (! from.empty()) { const auto s = from.back(); from.pop_back(); if (alike (s.patch, now.patch)) continue; to.push_back (now); restore (s); return true; } return false; }

void EvensongProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const auto p = patch(); juce::XmlElement x ("EVENSONG"); x.setAttribute ("version", 1); x.setAttribute ("program", current); x.setAttribute ("userPreset", userPresetName); x.setAttribute ("made", madeAs); x.setAttribute ("plays", fits.load()); if (keepWords) x.setAttribute ("keepWords", 1);
    auto* k = x.createNewChildElement ("KNOBS"); for (size_t i = 0; i < kParams; ++i) k->setAttribute (defs()[i].id, juce::String (p.v[i], 6));
    for (const auto& w : p.verse) { auto* e = x.createNewChildElement ("VERSE"); e->setAttribute ("words", juce::String::fromUTF8 (w.text.c_str())); e->setAttribute ("english", w.english ? 1 : 0); e->setAttribute ("length", w.lane.length); juce::StringArray a; for (const auto& s : w.lane.step) a.add (juce::String (s.kind) + " " + juce::String (s.times) + " " + juce::String (s.move) + " " + juce::String (s.size) + " " + juce::String (s.loud, 3)); e->setAttribute ("steps", a.joinIntoString (",")); }
    for (const auto& w : p.said) { auto* e = x.createNewChildElement ("SAID"); e->setAttribute ("word", juce::String::fromUTF8 (w.word.c_str())); e->setAttribute ("sound", juce::String::fromUTF8 (w.sound.c_str())); e->setAttribute ("english", w.english ? 1 : 0); }
    for (const auto& m : p.marks) { auto* e = x.createNewChildElement ("MARK"); e->setAttribute ("beat", m.beat); e->setAttribute ("verse", m.verse); e->setAttribute ("word", m.word); }
    { auto now = std::make_unique<Places>(); { const juce::SpinLock::ScopedLockType l (placeLock); now->count = learnt->count; std::copy_n (learnt->place.begin(), learnt->count, now->place.begin()); } if (now->count > 0) x.createNewChildElement ("SONG")->setAttribute ("sung", juce::String (now->written())); }
    copyXmlToBinary (x, dest);
}
void EvensongProcessor::setStateInformation (const void* data, int size)
{
    const auto x = getXmlFromBinary (data, size); if (x == nullptr || ! x->hasTagName ("EVENSONG")) return; const juce::ScopedLock l (tableLock); Patch p; for (auto& w : p.verse) w.lane = plainLane();
    if (auto* k = x->getChildByName ("KNOBS")) for (size_t i = 0; i < kParams; ++i) if (k->hasAttribute (defs()[i].id)) { const float f = k->getStringAttribute (defs()[i].id).getFloatValue(); if (std::isfinite (f)) p.v[i] = juce::jlimit (defs()[i].lo, defs()[i].hi, f); }
    size_t v = 0; for (auto* e : x->getChildWithTagNameIterator ("VERSE"))
    {
        if (v >= kVerses) break; auto& w = p.verse[v++]; w.text = e->getStringAttribute ("words").substring (0, 4000).toStdString(); w.english = e->getBoolAttribute ("english", true); w.lane.length = juce::jlimit (1, kSteps, e->getIntAttribute ("length", kSteps)); const auto steps = juce::StringArray::fromTokens (e->getStringAttribute ("steps"), ",", "");
        for (int i = 0; i < juce::jmin (kSteps, steps.size()); ++i) { const auto q = juce::StringArray::fromTokens (steps[i], " ", ""); if (q.size() < 5) continue; auto& s = w.lane.step[(size_t) i]; s.kind = (unsigned char) juce::jlimit (0, 2, q[0].getIntValue()); s.times = (unsigned char) juce::jlimit (1, 4, q[1].getIntValue()); s.move = (signed char) juce::jlimit (-14, 14, q[2].getIntValue()); s.size = (signed char) juce::jlimit (-12, 12, q[3].getIntValue()); s.loud = juce::jlimit (0.f, 1.f, q[4].getFloatValue()); }
    }
    for (auto* e : x->getChildWithTagNameIterator ("SAID")) if (const auto w = plainWord (e->getStringAttribute ("word").toStdString()); ! w.empty() && p.said.size() < 5000) p.said.push_back ({ w, e->getStringAttribute ("sound").substring (0, 200).toStdString(), e->getBoolAttribute ("english", true) });
    if (soundOnly) p = mine (p); else      // the rest belongs to the project
    {
        for (auto* e : x->getChildWithTagNameIterator ("MARK")) p.marks.push_back ({ e->getDoubleAttribute ("beat"), e->getIntAttribute ("verse"), e->getIntAttribute ("word") }); tidy (p.marks); keepWords = x->getBoolAttribute ("keepWords");
        auto were = std::make_unique<Places>(); if (auto* e = x->getChildByName ("SONG")) were->read (e->getStringAttribute ("sung").toStdString()); { const juce::SpinLock::ScopedLockType h (placeLock); learnt->count = were->count; std::copy_n (were->place.begin(), were->count, learnt->place.begin()); } ++placeEdition;
    }
    const bool was = holdUndo; holdUndo = opening = true; current = juce::jlimit (0, (int) presets().size() - 1, x->getIntAttribute ("program")); fits = juce::jlimit (1, kPhrases - 1, x->getIntAttribute ("plays", SlowChords)); replace (p, x->getStringAttribute ("made")); userPresetName = x->getStringAttribute ("userPreset"); holdUndo = was; opening = false;
}
void EvensongProcessor::conjure() { auto q = ev::conjure (dice); q.patch = mine (q.patch); pushUndo(); const bool was = holdUndo; holdUndo = true; fits = q.play; replace (q.patch, juce::String (q.about)); holdUndo = was; }
void EvensongProcessor::rhythm (int v) { const auto l = anyLane (dice); edit ([&] (Patch& p) { p.verse[(size_t) v].lane = l; }); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EvensongProcessor(); }
