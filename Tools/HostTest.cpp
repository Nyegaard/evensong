// SPDX-License-Identifier: AGPL-3.0-or-later
// Loads the finished plugin file, as a music program does, and times it next to the same engine built into this program: a build setting that
// spoils only the plugin would go unseen otherwise.
// Usage: HostTest <Evensong.vst3>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/Patch.h"
#include <chrono>
#include <cstdio>
using namespace ev;

static constexpr double kRate = 48000; static constexpr int kBlock = 256, kBlocks = 375, kRounds = 4, kNotes[] { 50, 57, 62, 65 };
static double seconds() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); fails += ok ? 0 : 1; }

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 2) { std::printf ("HostTest <Evensong.vst3>\n"); return 2; } skipTiny();
    const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
    const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])).getFullPathName();
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, file);
    check (found.size() == 1, "one plugin in the file"); if (found.isEmpty()) return 1;
    check (found[0]->name == "Evensong" && found[0]->manufacturerName == "Portamancer", found[0]->name + " by " + found[0]->manufacturerName + ", version " + found[0]->version);
    juce::String trouble; auto p = format.createInstanceFromDescription (*found[0], kRate, kBlock, trouble); check (p != nullptr, "it loads. " + trouble); if (p == nullptr) return 1;
    p->enableAllBuses(); p->setRateAndBufferSizeDetails (kRate, kBlock); p->prepareToPlay (kRate, kBlock); pump (200);
    juce::AudioBuffer<float> buf (juce::jmax (2, p->getTotalNumOutputChannels()), kBlock); juce::MidiBuffer midi;
    check (p->getNumPrograms() == (int) presets().size(), juce::String (p->getNumPrograms()) + " sounds");
    for (const char* sound : { "Evensong", "Sanctus", "Diva" })
    {
        int which = 0; while (which < (int) presets().size() - 1 && juce::String (presets()[(size_t) which].name) != sound) ++which;
        p->setCurrentProgram (which); for (int i = 0; i < 40; ++i) { buf.clear(); midi.clear(); p->processBlock (buf, midi); pump (10); }
        const auto patch = presetPatch (which); Engine own; own.prepare (kRate); own.adopt (songbook (patch)); Clock clock; float l[kBlock], r[kBlock]; double best[2] { 1e9, 1e9 }; float peak = 0; bool finite = true;
        // in turns, and the quickest round counts: whatever else the computer does only ever adds
        for (int round = 0; round < kRounds; ++round) for (int who = 0; who < 2; ++who)
        {
            double t = 0; for (int k = 0; k < kBlocks; ++k)
            {
                buf.clear(); midi.clear(); const bool down = k == 0, up = k == kBlocks * 3 / 4;
                if (who == 0) for (int n : kNotes) { if (down) midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); if (up) midi.addEvent (juce::MidiMessage::noteOff (1, n), 0); }
                const double from = seconds(); if (who == 0) p->processBlock (buf, midi); else { for (int n : kNotes) { if (down) own.noteOn (n, 0.8f); if (up) own.noteOff (n); } own.render (l, r, kBlock, patch.v, clock); } t += seconds() - from;
                if (who == 0) for (int c = 0; c < 2; ++c) for (int i = 0; i < kBlock; ++i) { const float x = buf.getSample (c, i); finite = finite && std::isfinite (x); peak = std::max (peak, std::abs (x)); }
            }
            best[who] = std::min (best[who], t * kRate / (kBlocks * kBlock) * 100); pump (1);
        }
        check (finite && peak > 0.02f && peak <= 1.f && best[0] < best[1] * 1.6 + 1, juce::String (sound) + ": the finished plugin takes " + juce::String (best[0], 1) + "% of one core, the engine by itself " + juce::String (best[1], 1) + "%, peak " + juce::String (peak, 2));
    }
    juce::MemoryBlock state; p->getStateInformation (state); p->setStateInformation (state.getData(), (int) state.getSize()); pump (100); check (state.getSize() > 100, "a project can be saved and opened");
    p->releaseResources(); p.reset(); std::printf (fails ? "%d failed\n" : "All good\n", fails); return fails ? 1 : 0;
}
