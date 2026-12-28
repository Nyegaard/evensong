// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Record.h"
#include <cmath>
#include <memory>
#include <thread>

namespace ev
{
// ------------------------------------------------------------------ who is heard
bool heard (const Values& v, int s) { bool solo = false; for (int i = 0; i < kSingers; ++i) solo = solo || v[(size_t) (Solo0 + i)] > 0.5f; return v[(size_t) singerParam (s, SOn)] > 0.5f && (solo ? v[(size_t) (Solo0 + s)] > 0.5f : v[(size_t) (Mute0 + s)] < 0.5f); }
void quieten (Values& v)
{
    bool solo = false; for (int i = 0; i < kSingers; ++i) solo = solo || v[(size_t) (Solo0 + i)] > 0.5f; for (int i = 0; i < kSingers; ++i) if (solo ? v[(size_t) (Solo0 + i)] < 0.5f : v[(size_t) (Mute0 + i)] > 0.5f) v[(size_t) singerParam (i, SLevel)] = -100;      // far below anything you could set by hand
}

// ------------------------------------------------------------------ the last thing they sang
std::uint64_t Session::print() const
{
    std::uint64_t h = 1469598103934665603ull; const auto eat = [&h] (const void* x, size_t n) { const auto* p = static_cast<const unsigned char*> (x); for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull; }; const auto one = [&eat] (const auto& x) { eat (&x, sizeof x); };
    for (const float x : patch.v) one (x); for (const auto& w : patch.verse) { eat (w.text.data(), w.text.size()); one (w.english); one (w.lane.length); for (const auto& s : w.lane.step) { one (s.kind); one (s.times); one (s.move); one (s.size); one (s.loud); } } for (const auto& s : patch.said) { eat (s.word.data(), s.word.size()); eat (s.sound.data(), s.sound.size()); one (s.english); }
    one (rate); one (bpm); one (beat); one (beats); one (running); for (const auto& e : events) { one (e.at); one (e.value); one (e.nth); one (e.note); one (e.kind); one (e.verse); } return h;
}
Session sessionFrom (std::vector<Played> log, double now, double bar)
{
    Session s; bar = std::clamp (bar, 1.0, 16.0); struct Part { size_t from = 0, to = 0; double at = 0, end = 0; }; std::vector<Part> parts; std::array<bool, 128> down {}; int held = 0; double last = -1e9; bool cut = true;
    for (size_t i = 0; i < log.size(); ++i)
    {
        const auto& e = log[i]; if (e.kind == Played::Cut) { cut = true; continue; } const auto note = (size_t) (e.note & 127); if (e.kind != Played::On && e.kind != Played::Off) { if (! parts.empty() && ! cut) parts.back().to = i + 1; continue; }
        if (e.kind == Played::On) { if ((held == 0 && (cut || e.at - last > std::max (2.5, bar * 60 / std::max (20.f, e.bpm)))) || parts.empty()) { parts.push_back ({ i, i + 1, e.at, e.at }); down.fill (false); held = 0; } cut = false; if (! down[note]) { down[note] = true; ++held; } }
        else { if (parts.empty()) continue; if (down[note]) { down[note] = false; --held; } last = e.at; } parts.back().to = i + 1; parts.back().end = e.at;
    }
    if (parts.empty()) return s; if (held > 0) parts.back().end = std::max (parts.back().end, now); auto p = parts.back(); if (parts.size() > 1) if (const auto& q = parts[parts.size() - 2]; p.end - p.at < 0.5 * (q.end - q.at)) p = q;      // it only just began again: the round before it is what you mean
    if (p.end - p.at > 64) { for (size_t i = p.from; i < p.to; ++i) if (log[i].kind == Played::On && log[i].nth >= 0 && p.end - log[i].at <= 64) { p.from = i; p.at = log[i].at; break; } }
    const auto& first = log[p.from]; s.bpm = std::clamp ((double) first.bpm, 20.0, 900.0); s.running = first.running; const double per = s.bpm / 60; s.beat = s.running ? std::floor ((first.beat + 0.1) / bar) * bar : 0; const auto when = [&] (const Played& e) { return std::max (0.0, s.running ? (e.beat - s.beat) / per : e.at - first.at); };
    down.fill (false); double end = 0; float bend = 0, wheel = 0, press = 0; for (size_t i = p.from; i-- > 0;) { const auto& e = log[i]; if (e.kind == Played::BendTo && bend == 0) bend = e.value; if (e.kind == Played::WheelTo && wheel == 0) wheel = e.value; if (e.kind == Played::PressTo && press == 0) press = e.value; if (first.at - e.at > 60) break; }
    const auto before = [&] (unsigned char kind, float v) { if (v != 0) { Played e; e.kind = kind; e.value = v; e.verse = first.verse; s.events.push_back (e); } }; before (Played::BendTo, bend); before (Played::WheelTo, wheel); before (Played::PressTo, press);
    for (size_t i = p.from; i < p.to; ++i) { auto e = log[i]; if (e.kind == Played::Cut) continue; e.at = when (e); if (e.kind == Played::On) down[(size_t) (e.note & 127)] = true; if (e.kind == Played::Off) { if (! down[(size_t) (e.note & 127)]) continue; down[(size_t) (e.note & 127)] = false; } end = std::max (end, e.at); s.events.push_back (e); }
    for (int n = 0; n < 128; ++n) if (down[(size_t) n]) { Played e; e.kind = Played::Off; e.note = (short) n; e.at = std::max (end, p.end - p.at); s.events.push_back (e); } if (! s.events.empty()) end = std::max (end, s.events.back().at); s.beats = std::max (1.0, std::ceil ((end * per - 0.2) / bar)) * bar; return s;
}
Session sessionOf (int phrase, double bpm)
{
    Session s; s.bpm = bpm; s.beats = phraseBeats (phrase); for (const auto& x : phraseOf (phrase)) { Played e; e.at = x.at * 60 / bpm; e.beat = x.at; e.note = (short) x.note; e.value = x.vel; e.kind = Played::On; s.events.push_back (e); e.at = std::min (s.beats, x.at + x.len) * 60 / bpm; e.kind = Played::Off; s.events.push_back (e); }
    std::stable_sort (s.events.begin(), s.events.end(), [] (const Played& a, const Played& b) { return a.at < b.at || (a.at == b.at && a.kind == Played::Off && b.kind != Played::Off); }); return s;
}

// ------------------------------------------------------------------ sing it once more
float Take::peak() const { float p = 0; for (const auto* x : { &l, &r }) for (const float v : *x) p = std::max (p, std::abs (v)); return p; }
static bool perform (const Session& s, const Values& v, const Songbook& book, Take& t, bool loop, std::vector<Sung>* notes, const Halt* stop)
{
    skipTiny();
    auto e = std::make_unique<Engine>(); e->seed (0x5eed1234u); e->prepare (s.rate); e->adopt (book); const auto given = [&] { return stop != nullptr && stop->load(); }; const size_t late = v[Ahead] > 0.5f ? (size_t) e->latency() : 0, whole = (size_t) std::llround (s.beats * 60 / s.bpm * s.rate), most = whole + (size_t) (14 * s.rate); const double per = s.bpm / 60 / s.rate;
    // a verse has to be there before its first key: the engine turns the page at its next step
    std::vector<Played> list; int verse = std::clamp ((int) v[VerseP], 0, kVerses - 1); const bool chant = v[Chant] > 0.5f; for (const auto& x : s.events) { if (x.kind == Played::On && x.nth >= 0 && x.verse != verse) { Played c; c.kind = Played::Cut; c.verse = x.verse; verse = x.verse; c.at = std::max (0.0, x.at - (chant ? 0 : 0.004)); list.push_back (c); } list.push_back (x); } std::stable_sort (list.begin(), list.end(), [] (const Played& a, const Played& b) { return a.at < b.at; });
    Clock c; c.bpm = s.bpm; c.beat = s.beat; c.running = s.running; std::vector<float> l, r; l.reserve (most + late); r.reserve (most + late); std::vector<Sung> open; int page = std::clamp ((int) v[VerseP], 0, kVerses - 1); size_t next = 0; bool singing = true; double quiet = 0;
    const auto run = [&] (size_t to)
    {
        while (l.size() < to)
        {
            const size_t at = l.size(), n = std::min<size_t> (2048, to - at); l.resize (at + n); r.resize (at + n); e->render (l.data() + at, r.data() + at, (int) n, v, c); c.beat += (double) n * per; if (given()) return false; double sum = 0; for (size_t i = at; i < at + n; ++i) sum += l[i] * (double) l[i] + r[i] * (double) r[i]; quiet = sum / (double) n < 2e-7 ? quiet + (double) n / s.rate : 0;
            if (notes != nullptr) for (int i = 0; i < e->toldCount; ++i) { const auto& o = e->told[(size_t) i]; const double beat = ((double) (at + (size_t) std::max (0, o.at)) - (double) late) * per; for (size_t k = 0; k < open.size();) if (open[k].note == o.note && open[k].channel == o.channel + 1) { auto x = open[k]; x.length = std::max (0.03, beat - x.beat); notes->push_back (x); open.erase (open.begin() + (long) k); } else ++k; if (o.vel > 0) open.push_back ({ std::max (0.0, beat), 0, o.note, o.vel, o.channel + 1 }); }
        }
        return true;
    };
    while (singing)
    {
        if (next < list.size()) { const auto& x = list[next]; if (! run (std::min (most, (size_t) std::llround (x.at * s.rate)))) return false; ++next; switch (x.kind)
        {
            case Played::On: if (x.nth >= 0 && ! chant) e->jump (x.nth % std::max (1, book[(size_t) page].count)); e->noteOn (x.note, x.value); break; case Played::Off: e->noteOff (x.note); break; case Played::BendTo: e->bend (x.value); break; case Played::WheelTo: e->wheel (x.value); break; case Played::PressTo: e->press (x.value); break;
            case Played::PedalTo: e->pedal (x.value > 0.5f); break; case Played::Drum: e->drum (x.note, x.value); break; default: page = x.verse; e->switchVerse (page); break;
        } continue; }
        if (! run (std::min (most + late, l.size() + 4096))) return false; singing = l.size() < whole + late || (quiet < 0.25 && l.size() < most + late);
    }
    if (notes != nullptr) for (auto& x : open) { x.length = std::max (0.03, s.beats - x.beat); notes->push_back (x); }
    l.erase (l.begin(), l.begin() + (long) std::min (late, l.size())); r.erase (r.begin(), r.begin() + (long) std::min (late, r.size())); if (l.size() <= whole) { l.resize (whole, 0.f); r.resize (whole, 0.f); }
    // the end is always silence, also when a room would have gone on for ever
    const size_t fade = std::min (l.size(), (size_t) (0.4 * s.rate)); if (l.size() >= most) for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; l[l.size() - 1 - i] *= g; r[r.size() - 1 - i] *= g; }
    if (loop) { for (size_t i = whole; i < l.size(); ++i) { l[i % whole] += l[i]; r[i % whole] += r[i]; } l.resize (whole); r.resize (whole); }      // what still rings goes under the beginning, so it can go round and round
    t.l = std::move (l); t.r = std::move (r); return true;
}
std::vector<Take> record (const Session& s, int kind, const Halt* stop, std::vector<Sung>* notes)
{
    std::vector<Take> out; if (s.events.empty() || s.beats <= 0) return out; auto v = s.patch.v; const auto book = songbook (s.patch); const auto all = v; quieten (v);
    if (kind != EachAlone) { if (notes != nullptr) v[MidiOut] = WhatTheySing; Take t; if (! perform (s, v, book, t, kind == AsLoop, notes, stop)) return out; out.push_back (std::move (t)); }
    else
    {
        for (int i = 0; i < kSingers; ++i) if (heard (all, i)) { Take t; t.singer = i; out.push_back (std::move (t)); } std::atomic<size_t> next { 0 }; std::atomic<bool> fine { true };
        const auto work = [&] { for (size_t i; (i = next++) < out.size() && fine;) { auto w = all; for (int k = 0; k < kSingers; ++k) if (k != out[i].singer) w[(size_t) singerParam (k, SLevel)] = -100; if (! perform (s, w, book, out[i], false, nullptr, stop)) fine = false; } }; std::thread other (work); work(); other.join(); if (! fine) return {};
    }
    float top = 0; for (const auto& t : out) top = std::max (top, t.peak()); if (top > 0.98f) for (auto& t : out) for (auto* x : { &t.l, &t.r }) for (auto& y : *x) y *= 0.98f / top; return out;
}
} // namespace ev
