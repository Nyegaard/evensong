// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Ui.h"

namespace evui
{
using namespace ev;
juce::Font font (float size, bool bold) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Font serif (float size, bool bold)
{
   #if JUCE_WINDOWS
    static const juce::String name ("Palatino Linotype");
   #elif JUCE_MAC
    static const juce::String name ("Palatino");
   #else
    static const juce::String name (juce::Font::getDefaultSerifFontName());
   #endif
    return juce::Font (juce::FontOptions (name, size, bold ? juce::Font::bold : juce::Font::plain));
}
juce::Colour singerColour (int s) { static const juce::uint32 c[] = { 0xff5b8cff, 0xff34c4b2, 0xff93d25a, 0xffa67cff, 0xffffb340, 0xffff6f91, 0xffff8652, 0xffe57dff }; return juce::Colour (c[(size_t) juce::jlimit (0, 7, s)]); }

void sheet (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    r = r.reduced (0.5f); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff191626), r.getX(), r.getY(), col::panel, r.getX(), r.getY() + 60.f, false)); g.fillRoundedRectangle (r, corner); g.setColour (col::line.withAlpha (0.8f)); g.drawRoundedRectangle (r, corner, 1.f);
}

Look::Look()
{
    setColour (juce::ResizableWindow::backgroundColourId, col::bg); setColour (juce::Label::textColourId, col::muted); setColour (juce::ComboBox::backgroundColourId, col::panel2); setColour (juce::ComboBox::outlineColourId, col::line); setColour (juce::ComboBox::textColourId, col::text); setColour (juce::ComboBox::arrowColourId, col::accent);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff181523)); setColour (juce::PopupMenu::textColourId, col::text); setColour (juce::PopupMenu::headerTextColourId, col::accent); setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha (0.26f)); setColour (juce::PopupMenu::highlightedTextColourId, col::text);
    setColour (juce::TextButton::buttonColourId, col::panel2); setColour (juce::TextButton::buttonOnColourId, col::accent.withAlpha (0.32f)); setColour (juce::TextButton::textColourOffId, col::text); setColour (juce::TextButton::textColourOnId, col::text);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff08070e)); setColour (juce::TextEditor::textColourId, col::text); setColour (juce::TextEditor::outlineColourId, col::line); setColour (juce::TextEditor::focusedOutlineColourId, col::accent); setColour (juce::TextEditor::highlightColourId, col::accent.withAlpha (0.35f)); setColour (juce::TextEditor::highlightedTextColourId, col::text); setColour (juce::CaretComponent::caretColourId, col::accent); setColour (juce::ScrollBar::thumbColourId, col::accent.withAlpha (0.55f));
}
void Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f); g.setColour (col::panel2); g.fillRoundedRectangle (b, 6.f); g.setColour (box.isMouseOver (true) ? col::accent.withAlpha (0.7f) : col::line); g.drawRoundedRectangle (b, 6.f, 1.f); juce::Path a; const float x = (float) w - 13.f, y = (float) h * 0.5f; a.addTriangle (x - 4.f, y - 2.f, x + 4.f, y - 2.f, x, y + 3.f); g.setColour (col::accent); g.fillPath (a);
}
void Look::positionComboBoxText (juce::ComboBox& box, juce::Label& l) { l.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2); l.setFont (getComboBoxFont (box)); l.setJustificationType (juce::Justification::centredLeft); }
void Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down) { const auto r = b.getLocalBounds().toFloat().reduced (0.5f); g.setColour (c.brighter (down ? 0.35f : over ? 0.16f : 0.f)); g.fillRoundedRectangle (r, 6.f); g.setColour (b.getToggleState() || over ? col::accent.withAlpha (0.8f) : col::line); g.drawRoundedRectangle (r, 6.f, 1.f); }

static void ring (juce::Graphics& g, juce::Point<float> m, float radius, float at, float zero, juce::Colour c, float thick)
{
    constexpr float a0 = -2.4f, a1 = 2.4f; const juce::PathStrokeType stroke (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); juce::Path back; back.addCentredArc (m.x, m.y, radius, radius, 0, a0, a1, true); g.setColour (col::line); g.strokePath (back, stroke);
    if (std::abs (at - zero) > 0.01f) { juce::Path arc; arc.addCentredArc (m.x, m.y, radius, radius, 0, std::min (zero, at), std::max (zero, at), true); g.setColour (c.withAlpha (0.22f)); g.strokePath (arc, juce::PathStrokeType (thick * 2.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour (c); g.strokePath (arc, stroke); }
}
static void cap (juce::Graphics& g, juce::Point<float> m, float k, float at, bool hot)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4b4461), m.x - k * 0.5f, m.y - k, juce::Colour (0xff17141f), m.x + k * 0.5f, m.y + k, false)); g.fillEllipse (m.x - k, m.y - k, 2 * k, 2 * k); g.setColour (juce::Colours::black.withAlpha (0.55f)); g.drawEllipse (m.x - k, m.y - k, 2 * k, 2 * k, 1.f);
    g.setColour (hot ? juce::Colours::white : col::text); g.drawLine (m.x + 0.35f * k * std::sin (at), m.y - 0.35f * k * std::cos (at), m.x + 0.85f * k * std::sin (at), m.y - 0.85f * k * std::cos (at), juce::jmax (2.4f, k * 0.12f));
}
void drawDial (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& name, const juce::String& value, float turn, float from, juce::Colour c, bool hot)
{
    auto r = area; g.setColour (hot ? col::text : col::muted); g.setFont (font (12.5f)); g.drawFittedText (name, r.removeFromTop (17).reduced (2, 0), juce::Justification::centred, 1, 0.58f); g.setColour (col::text); g.setFont (font (12.5f)); g.drawFittedText (value, r.removeFromBottom (17), juce::Justification::centred, 1, 0.7f);
    const auto q = r.toFloat().reduced (2.f); const float s = juce::jmin (q.getWidth(), q.getHeight(), 60.f) * 0.5f; const auto m = q.getCentre(); const float at = -2.4f + 4.8f * turn; ring (g, m, s - 2.f, at, -2.4f + 4.8f * from, c, 3.2f); cap (g, m, s - 8.f, at, hot);
}

// ------------------------------------------------------------------ one setting
DialBase::DialBase (EvensongProcessor::Dial& d, juce::Colour c, const juce::String& n) : dial (d), colour (c), called (n) { setTooltip (d.def().help == nullptr ? juce::String() : juce::String::fromUTF8 (d.def().help)); setRepaintsOnMouseActivity (false); }
void DialBase::sync() { const float v = dial.getValue(); const auto t = dial.getCurrentValueAsText(); if (std::abs (v - shown) > 0.0008f || t != shownText) { shown = v; shownText = t; repaint(); } }
void DialBase::paintBig (juce::Graphics& g)
{
    auto r = getLocalBounds(); const float v = dial.getValue(), at = -2.4f + 4.8f * v; const bool hot = isMouseOver() || moving; static const char* const names[] = { "whisper", "murmur", "sing", "belt", "scream" }; const auto value = r.removeFromBottom (18); const auto m = r.toFloat().getCentre().translated (0, 10.f); const float s = juce::jmin ((float) r.getWidth() * 0.5f - 46.f, (float) r.getHeight() * 0.5f - 12.f);
    const auto heat = col::cool.interpolatedWith (col::accent, juce::jlimit (0.f, 1.f, v * 2.f)).interpolatedWith (juce::Colour (0xffff5a3c), juce::jlimit (0.f, 1.f, v * 2.2f - 1.2f)); g.setGradientFill (juce::ColourGradient (heat.withAlpha (0.10f + 0.22f * v), m, juce::Colours::transparentBlack, m.translated (s * 1.7f, 0), true)); g.fillEllipse (juce::Rectangle<float> (s * 3.4f, s * 3.4f).withCentre (m)); ring (g, m, s - 4.f, at, -2.4f, heat, 6.f); cap (g, m, s - 14.f, at, hot);
    g.setFont (font (12.f)); for (int i = 0; i < 5; ++i) { const float a = -2.4f + 4.8f * (float) i / 4.f, near2 = juce::jlimit (0.f, 1.f, 1.f - std::abs (v * 4.f - (float) i)); g.setColour (col::muted.interpolatedWith (heat.brighter (0.4f), near2)); const auto p = m + juce::Point<float> (std::sin (a), -std::cos (a)) * (s + (i == 2 ? 9.f : 6.f)); const juce::Rectangle<float> b (i == 2 ? p.x - 40.f : i < 2 ? p.x - 82.f : p.x + 2.f, p.y - 8.f, 80.f, 16.f); g.drawText (names[i], b, i == 2 ? juce::Justification::centred : i < 2 ? juce::Justification::centredRight : juce::Justification::centredLeft, false); }
    g.setColour (col::text); g.setFont (serif (17.f, true)); g.drawText ("Effort", value.withWidth (value.getWidth() / 2 - 4), juce::Justification::centredRight); g.setFont (font (13.5f)); g.setColour (heat.brighter (0.3f)); g.drawText (dial.getCurrentValueAsText(), value.withTrimmedLeft (value.getWidth() / 2 + 4), juce::Justification::centredLeft);
}
void DialBase::paint (juce::Graphics& g)
{
    if (big) { paintBig (g); return; } const auto& d = dial.def(); const juce::String name = called.isNotEmpty() ? called : juce::String (d.name); const bool hot = isMouseOver() || moving; if (! isList() && ! isSwitch()) { drawDial (g, getLocalBounds(), name, dial.getCurrentValueAsText(), dial.getValue(), d.lo < 0 && d.hi > 0 ? toTurn (d, 0) : 0, colour, hot); return; }
    auto r = getLocalBounds(); g.setColour (hot ? col::text : col::muted); g.setFont (font (12.5f)); g.drawFittedText (name, r.removeFromTop (17).reduced (2, 0), juce::Justification::centred, 1, 0.58f); const bool roomy = r.getHeight() > 44; const auto b = r.withSizeKeepingCentre (r.getWidth() - 6, juce::jmin (roomy ? 36 : 26, r.getHeight() - 2)).translated (0, roomy ? -6 : -1).toFloat(); const bool on = isSwitch() && dial.real() > 0.5f;
    g.setColour (on ? colour.withAlpha (0.35f) : col::panel2); g.fillRoundedRectangle (b, 6.f); g.setColour (hot || on ? colour : col::line); g.drawRoundedRectangle (b, 6.f, 1.f); g.setColour (col::text); g.setFont (font (12.5f)); g.drawFittedText (dial.getCurrentValueAsText(), b.toNearestInt().reduced (5, 0).withTrimmedRight (isList() ? 8 : 0), juce::Justification::centred, roomy ? 2 : 1, 0.75f);
    if (isList()) { juce::Path a; const float x = b.getRight() - 8.f, y = b.getCentreY(); a.addTriangle (x - 3.f, y - 1.5f, x + 3.f, y - 1.5f, x, y + 2.5f); g.setColour (colour); g.fillPath (a); }
}
void DialBase::mouseDown (const juce::MouseEvent& e) { if (isList() || isSwitch() || e.mods.isPopupMenu()) return; turn = dial.getValue(); last = 0; moving = false; }
void DialBase::mouseDrag (const juce::MouseEvent& e)
{
    if (isList() || isSwitch() || e.mods.isPopupMenu() || (! moving && e.getDistanceFromDragStart() < 3)) return; const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()); if (! moving) { moving = true; last = d; dial.begin(); } turn = juce::jlimit (0.f, 1.f, turn + (d - last) * (e.mods.isShiftDown() ? 0.0007f : big ? 0.0035f : 0.005f)); last = d;
    float v = fromTurn (dial.def(), turn); if (dial.def().lo < 0 && ! e.mods.isShiftDown() && std::abs (turn - toTurn (dial.def(), 0)) < 0.012f) v = 0; dial.put (v); sync(); repaint();
}
void DialBase::mouseUp (const juce::MouseEvent& e)
{
    if (moving) { moving = false; dial.end(); repaint(); return; } if (e.mods.isPopupMenu() || ! getLocalBounds().contains (e.getPosition()) || e.getNumberOfClicks() > 1) return; if (isSwitch()) { dial.begin(); dial.put (dial.real() > 0.5f ? 0.f : 1.f); dial.end(); sync(); } else if (isList()) pick(); else if (e.y > getHeight() - 18) askValue();
}
void DialBase::mouseDoubleClick (const juce::MouseEvent& e) { if (isList() || isSwitch() || e.y > getHeight() - 18) return; dial.begin(); dial.put (dial.def().def); dial.end(); sync(); }
void DialBase::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float by = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : w.deltaX; if (by == 0) return; const auto now = juce::Time::getMillisecondCounter(); const auto& d = dial.def(); if (now - wheeled > 900) dial.begin(); else dial.beginChangeGesture(); wheeled = now;
    if (d.show >= Whole) { wheelRest += by * 6; if (std::abs (by) > 0.05f && std::abs (wheelRest) < 1) wheelRest = by > 0 ? 1.f : -1.f; const float s = std::trunc (wheelRest); if (s != 0) { wheelRest = 0; dial.put (juce::jlimit (d.lo, d.hi, std::round (dial.real()) + (isList() ? -s : s))); } } else dial.put (fromTurn (d, juce::jlimit (0.f, 1.f, dial.getValue() + by * (e.mods.isShiftDown() ? 0.02f : 0.12f)))); dial.end(); sync();
}
void DialBase::pick()
{
    juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); const auto c = choicesOf (dial.def()); for (int i = 0; i < c.size(); ++i) m.addItem (i + 1, c[i], true, i == juce::roundToInt (dial.real())); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<DialBase> (this)] (int id) { if (safe == nullptr || id == 0) return; safe->dial.begin(); safe->dial.put ((float) (id - 1)); safe->dial.end(); safe->sync(); });
}
void DialBase::askValue()
{
    typing = std::make_unique<juce::TextEditor>(); auto& t = *typing; t.setFont (font (13.f)); t.setJustification (juce::Justification::centred); t.setText (dial.getCurrentValueAsText(), false); addAndMakeVisible (t); t.setBounds (getLocalBounds().removeFromBottom (20)); t.selectAll(); t.grabKeyboardFocus(); const auto close = [safe = juce::Component::SafePointer<DialBase> (this)] (bool take) { if (safe == nullptr || safe->typing == nullptr || ! safe->typing->isVisible()) return; safe->typing->setVisible (false); if (take) { safe->dial.begin(); safe->dial.put (fromWords (safe->dial.def(), safe->typing->getText())); safe->dial.end(); safe->sync(); } }; t.onReturnKey = [close] { close (true); }; t.onEscapeKey = [close] { close (false); }; t.onFocusLost = [close] { close (true); };
}

// ------------------------------------------------------------------ one of several
Tabs::Tabs (juce::StringArray n, std::function<void (int)> f) : names (std::move (n)), onPick (std::move (f)) {}
void Tabs::paint (juce::Graphics& g)
{
    const float w = (float) getWidth() / (float) names.size(); for (int i = 0; i < names.size(); ++i) { const auto b = juce::Rectangle<float> (w * (float) i, 0.f, w, (float) getHeight()).reduced (1.5f, 0.5f); g.setColour (i == chosen ? col::accent.withAlpha (0.26f) : i == hot ? col::panel2.brighter (0.2f) : col::panel2); g.fillRoundedRectangle (b, 6.f); g.setColour (i == chosen ? col::accent.withAlpha (0.85f) : col::line); g.drawRoundedRectangle (b, 6.f, 1.f); if (i == lit) { g.setColour (col::accent); g.fillEllipse (b.getRight() - 8.f, b.getY() + 3.5f, 4.5f, 4.5f); } g.setColour (i == chosen ? col::text : col::muted); g.setFont (font (13.5f, i == chosen)); g.drawFittedText (names[i], b.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.8f); }
}
void Tabs::mouseDown (const juce::MouseEvent& e) { const int i = at (e.position.x); chosen = i; repaint(); if (onPick) onPick (i); }
void Tabs::mouseMove (const juce::MouseEvent& e) { if (const int i = at (e.position.x); i != hot) { hot = i; repaint(); } }
} // namespace evui
