// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Little MIDI activity lights: each lamp flashes when its counter moves and shows what came through.
// Shared by Portamancer, Undertow and Ossuary (each project has its own copy).
#include <juce_gui_basics/juce_gui_basics.h>

namespace fam
{
class MidiLamps : public juce::Component, private juce::Timer
{
public:
    struct Lamp
    {
        juce::String label;
        std::function<int()> counter;              // goes up by one per event
        std::function<juce::String()> detail;      // optional: what the last event was
        std::function<bool()> enabled;             // optional: greyed out when false
        int last = 0;
        float glow = 0.f;
    };

    MidiLamps() { setInterceptsMouseClicks (false, false); startTimerHz (30); }

    void add (juce::String label, std::function<int()> counter, std::function<juce::String()> detail = {}, std::function<bool()> enabled = {})
    {
        lamps.push_back ({ std::move (label), std::move (counter), std::move (detail), std::move (enabled) });
        lamps.back().last = lamps.back().counter ? lamps.back().counter() : 0;
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Colour accent { 0xff5cf2a6 }, gold { 0xfff2b84b }, muted { 0xff8aa398 }, text { 0xffe8efe9 };
        float x = 0.f;
        const float cy = getHeight() * 0.5f;
        g.setFont (juce::Font (juce::FontOptions (11.f)));
        g.setColour (muted);
        g.drawText ("MIDI", 0, 0, 34, getHeight(), juce::Justification::centredLeft);
        x = 36.f;
        for (const auto& l : lamps)
        {
            const bool on = ! l.enabled || l.enabled();
            const juce::Colour c = on ? accent : muted.withAlpha (0.35f);
            if (l.glow > 0.01f)
            {
                g.setColour (c.withAlpha (0.35f * l.glow));
                g.fillEllipse (x - 3.f, cy - 8.f, 16.f, 16.f);
            }
            g.setColour (l.glow > 0.01f ? c.interpolatedWith (gold, 0.25f * l.glow) : c.withAlpha (on ? 0.25f : 0.2f));
            g.fillEllipse (x + 1.f, cy - 4.f, 8.f, 8.f);
            g.setColour (on ? text.withAlpha (0.85f) : muted.withAlpha (0.5f));
            const int lw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), l.label) + 4;
            g.drawText (l.label, (int) x + 13, 0, lw, getHeight(), juce::Justification::centredLeft);
            x += 13.f + (float) lw;
            if (l.detail)
            {
                const auto d = l.detail();
                const int dw = juce::jmax (22, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), d) + 4);
                g.setColour (muted.withAlpha (on ? 0.4f + 0.6f * l.glow : 0.3f));
                g.drawText (d, (int) x, 0, dw, getHeight(), juce::Justification::centredLeft);
                x += (float) dw;
            }
            x += 12.f;
        }
    }

private:
    void timerCallback() override
    {
        bool dirty = false;
        for (auto& l : lamps)
        {
            const int c = l.counter ? l.counter() : 0;
            if (c != l.last) { l.last = c; l.glow = 1.f; dirty = true; }
            else if (l.glow > 0.f) { l.glow = juce::jmax (0.f, l.glow - 0.12f); dirty = true; }
        }
        if (dirty) repaint();
    }

    std::vector<Lamp> lamps;
};

inline juce::String noteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n < 0 ? juce::String ("-") : juce::String (names[n % 12]) + juce::String (n / 12);   // FL's naming: note 60 is C5
}
} // namespace fam
