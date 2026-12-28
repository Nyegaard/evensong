// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// A handle you drag out of the plugin and drop into the host: it writes a .mid file and hands it over.
// Shared by the family (each project has its own copy next to its Ui.h).
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Ui.h"

namespace evui
{
struct MidiNote { double start, length; int note; float velocity; int channel = 0; };   // beats; channel 0 = the drag's own

inline juce::MidiFile makeMidiFile (const std::vector<MidiNote>& notes, double lengthBeats, int channel, const juce::String& name)
{
    constexpr int tpq = 960;
    juce::MidiMessageSequence seq;
    auto meta = juce::MidiMessage::textMetaEvent (3, name); meta.setTimeStamp (0); seq.addEvent (meta);
    auto ts = juce::MidiMessage::timeSignatureMetaEvent (4, 4); ts.setTimeStamp (0); seq.addEvent (ts);
    for (const auto& n : notes)
    {
        const double on = std::round (n.start * tpq), off = std::round ((n.start + n.length) * tpq);
        if (off <= on) continue;
        const int ch = n.channel > 0 ? n.channel : channel;
        auto a = juce::MidiMessage::noteOn (ch, juce::jlimit (0, 127, n.note), juce::jlimit (0.01f, 1.f, n.velocity)); a.setTimeStamp (on);
        auto b = juce::MidiMessage::noteOff (ch, juce::jlimit (0, 127, n.note)); b.setTimeStamp (off);
        seq.addEvent (a); seq.addEvent (b);
    }
    seq.updateMatchedPairs();
    auto end = juce::MidiMessage::endOfTrack(); end.setTimeStamp (std::round (lengthBeats * tpq)); seq.addEvent (end);
    juce::MidiFile file;
    file.setTicksPerQuarterNote (tpq);
    file.addTrack (seq);
    return file;
}

class MidiDrag : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    // returns the notes to drag and the clip length in beats; no notes = nothing to drag
    std::function<std::pair<std::vector<MidiNote>, double>()> make;
    juce::String label, fileName = "clip", emptyMessage = "Nothing to drag yet";
    int channel = 1;

    MidiDrag() { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool hot = isMouseOverOrDragging();
        g.setColour (hot ? col::panel2.brighter (0.15f) : col::panel2);
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (hot ? col::accent : col::feature);
        g.drawRoundedRectangle (r, 6.f, 1.f);
        // grip: two columns of dots
        g.setColour (col::accent.withAlpha (0.8f));
        for (int c = 0; c < 2; ++c)
            for (int d = 0; d < 3; ++d) g.fillEllipse (10.f + c * 5.f, r.getCentreY() - 6.f + d * 5.f, 2.6f, 2.6f);
        g.setColour (flash > 0 ? col::accent2 : col::text);
        g.setFont (font (12.f));
        g.drawText (flash > 0 ? emptyMessage : label, getLocalBounds().withTrimmedLeft (24).reduced (4, 0), juce::Justification::centredLeft);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 4 || ! make) return;
        dragging = true;
        const auto [notes, beats] = make();
        if (notes.empty()) { flash = 60; startTimerHz (30); repaint(); return; }
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Portamancer family");
        dir.createDirectory();
        const auto file = dir.getChildFile (fileName + ".mid");
        file.deleteFile();
        if (auto out = file.createOutputStream())
        {
            makeMidiFile (notes, beats, channel, fileName).writeTo (*out);
            out->flush();
        }
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; repaint(); });
    }

private:
    void timerCallback() override { if (--flash <= 0) { flash = 0; stopTimer(); } repaint(); }
    bool dragging = false;
    int flash = 0;
};
} // namespace evui
