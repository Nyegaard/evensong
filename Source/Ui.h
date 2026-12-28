// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Colours, look, and the small controls the panels are made of
#include "HostMenu.h"
#include "PluginProcessor.h"

namespace evui
{
namespace col
{
    inline const juce::Colour bg      { 0xff0a0911 };
    inline const juce::Colour panel   { 0xff13111d };
    inline const juce::Colour panel2  { 0xff1f1c2d };
    inline const juce::Colour line    { 0xff373149 };
    inline const juce::Colour text    { 0xfff3eddf };
    inline const juce::Colour muted   { 0xffaaa2b8 };
    inline const juce::Colour accent  { 0xffecb95f };      // candlelight
    inline const juce::Colour cool    { 0xff8db2ff };      // moonlight
    inline const juce::Colour feature { 0xff5d5478 };      // things you can take hold of
    inline const juce::Colour accent2 { 0xffff9a7a };
}
juce::Font font (float size, bool bold = false);
juce::Font serif (float size, bool bold = false);
juce::Colour singerColour (int);
void sheet (juce::Graphics&, juce::Rectangle<float>, float corner = 9.f);
void drawDial (juce::Graphics&, juce::Rectangle<int>, const juce::String& name, const juce::String& value, float turn, float from, juce::Colour, bool hot);

class Look : public juce::LookAndFeel_V4
{
public:
    Look();
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (14.f); }
    juce::Font getPopupMenuFont() override { return font (14.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.f); }
};

// anything the window keeps up to date, some thirty times a second
struct Synced { virtual ~Synced() = default; virtual void sync() = 0; };

// One setting of the host's: a knob, a choice or a switch, whatever it needs to be
class DialBase : public juce::Component, public Synced, public juce::SettableTooltipClient
{
public:
    DialBase (EvensongProcessor::Dial&, juce::Colour, const juce::String& nameInstead = {});
    void paint (juce::Graphics&) override; void sync() override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override; void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); } void mouseExit (const juce::MouseEvent&) override { repaint(); }
    EvensongProcessor::Dial& dial; juce::Colour colour; juce::String called; bool big = false;       // big: Effort, with words around the edge

private:
    bool isList() const { return dial.def().show == ev::Choice; } bool isSwitch() const { return dial.def().show == ev::Switch; }
    void askValue(); void pick(); void paintBig (juce::Graphics&);
    float turn = 0, last = 0, shown = -9, wheelRest = 0; bool moving = false; juce::uint32 wheeled = 0; std::unique_ptr<juce::TextEditor> typing; juce::String shownText;
};
struct Dial : fam::HostMenu<DialBase> { Dial (EvensongProcessor::Dial& d, juce::Colour c, const juce::String& name = {}) : HostMenu (d, c, name) { hostParam = &d; } };

// a row of small buttons of which one is down: verses, pages
class Tabs : public juce::Component, public juce::SettableTooltipClient
{
public:
    Tabs (juce::StringArray, std::function<void (int)>);
    void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override; void mouseMove (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }
    void set (int i) { if (i != chosen) { chosen = i; repaint(); } } void light (int i) { if (i != lit) { lit = i; repaint(); } } int get() const { return chosen; }
private:
    int at (float x) const { return juce::jlimit (0, names.size() - 1, (int) (x / (float) getWidth() * (float) names.size())); }
    juce::StringArray names; std::function<void (int)> onPick; int chosen = 0, hot = -1, lit = -1;
};
} // namespace evui
