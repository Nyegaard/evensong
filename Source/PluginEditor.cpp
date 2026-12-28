// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"

using namespace ev;
using namespace evui;

static juce::PropertiesFile::Options settingsFile() { juce::PropertiesFile::Options o; o.applicationName = "Evensong"; o.folderName = "Portamancer family"; o.filenameSuffix = ".settings"; o.osxLibrarySubFolder = "Application Support"; o.millisecondsBeforeSaving = 800; return o; }

EvensongEditor::EvensongEditor (EvensongProcessor& p)
    : AudioProcessorEditor (&p), proc (p), stage (p), words (p, [this] (const juce::String& s) { say (s); }), mouth (p), voice (p), tabs ({ "Choir", "Chant", "Movers", "Sound", "Singers", "MIDI" }, [this] (int i) { open (i); }), choirPage (p), chant (p, [this] { return words.verse(); }, [this] (const juce::String& s) { say (s); }), movers (p), sound (p), singers (p, [this] (const juce::String& s) { say (s); }), midi (p), encore (p), audio (p, encore, [this] (const juce::String& s) { say (s); }), notes (p, encore, audio), keyboard (p.keys, juce::MidiKeyboardComponent::horizontalKeyboard), settings (settingsFile())
{
    setLookAndFeel (&look); pages = { &choirPage, &chant, &movers, &sound, &singers, &midi }; for (auto* c : std::initializer_list<juce::Component*> { &stage, &words, &mouth, &voice, &tabs }) addAndMakeVisible (c); for (auto* c : pages) addChildComponent (c); stage.onChoose = [this] (int s) { if (s >= 0) { singers.show (s); tabs.set (4); open (4); } }; singers.onChoose = [this] (int s) { stage.chosen = s; stage.repaint(); };
    const auto button = [this] (juce::TextButton& b, const char* tip, std::function<void()> f) { addAndMakeVisible (b); b.setTooltip (tip); b.onClick = std::move (f); b.setWantsKeyboardFocus (false); };
    button (prevBtn, "The sound before this one. Among your own sounds it goes round those", [this] { step1 (-1); }); button (nextBtn, "The next sound", [this] { step1 (1); }); button (undoBtn, "Takes back the last thing you did", [this] { proc.undo(); }); button (redoBtn, "And does it again after all", [this] { proc.redo(); }); button (helpBtn, "How to conduct them", [this] { help.setVisible (! help.isVisible()); help.toFront (false); });
    button (conjureBtn, "A new choir with new words and a new chant, that nobody has heard before", [this] { proc.conjure(); say ("Conjured. Play it, or press Play"); }); button (playBtn, "Plays something by itself, so you have your hands free. Never ends up in your song", [this] { proc.playOn = ! proc.playOn.load(); });
    const auto lamp = [this] (const char* name, EvensongProcessor::Lamp& l) { lamps.add (name, [&l] { return l.count.load(); }, [&l] { return fam::noteName (l.last.load()); }); }; lamp ("in", proc.notesIn); lamp ("drums", proc.drumsIn); lamp ("out", proc.notesOut); addAndMakeVisible (lamps);
    addAndMakeVisible (phraseBox); phraseBox.addItemList (kPhraseNames, 1); phraseBox.setSelectedId (proc.phrase.load() + 1, juce::dontSendNotification); phraseBox.setTooltip ("What Play plays. What fits: whatever suits the sound"); phraseBox.onChange = [this] { proc.phrase = phraseBox.getSelectedId() - 1; };
    addAndMakeVisible (audio); addAndMakeVisible (notes); addChildComponent (slip); words.onAsk = [this] (evui::Slip::Question q) { slip.ask (std::move (q)); };
    addAndMakeVisible (presetBox); presetBox.setTooltip ("Sounds it comes with, and your own"); presets = std::make_unique<fam::PresetMenu> (proc, presetBox, *this, "Evensong", ".evpreset", proc.userPresetName, fam::PresetMenu::Look { col::bg, juce::Colour (0xff181523), col::text, col::muted, col::accent }, [this] { say ({}); });
    presetBox.onPick = [this, was = presetBox.onPick] (int id) { const bool loads = id < 900 || id > 999, held = proc.holdUndo; if (loads) { proc.pushUndo(); proc.holdUndo = proc.soundOnly = true; } was (id); proc.soundOnly = false; if (loads) { proc.holdUndo = held; if (proc.value (Chant) > 0.5f) { tabs.set (1); open (1); } } };
    addAndMakeVisible (keyboard); keyboard.setAvailableRange (24, 96); keyboard.setOctaveForMiddleC (5); keyboard.setScrollButtonsVisible (false); keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d2c4)); keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff16131d)); keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::accent.withAlpha (0.85f)); keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::accent.withAlpha (0.35f)); keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff6e6678)); keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack); keyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff5b5368)); keyboard.setWantsKeyboardFocus (false);
    addChildComponent (help); addChildComponent (troubleText); troubleText.setJustificationType (juce::Justification::centred); troubleText.setColour (juce::Label::textColourId, col::text); troubleText.setFont (font (16.f)); troubleText.setInterceptsMouseClicks (false, false);
    open (proc.value (Chant) > 0.5f ? 1 : 0); setResizable (true, true); setResizeLimits (1100, 720, 3840, 2160); const int w = remembers ? settings.getIntValue ("width", 1360) : 1360, h = remembers ? settings.getIntValue ("height", 860) : 860; setSize (juce::jlimit (1100, 3840, w), juce::jlimit (720, 2160, h)); ready = true; step (0.016); startTimerHz (30);
    gl.setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2); gl.setRenderer (this); gl.setComponentPaintingEnabled (true); gl.setContinuousRepainting (false); if (draws) { gl.attachTo (*this); vblank = std::make_unique<juce::VBlankAttachment> (this, [this] { frame(); }); }
}
EvensongEditor::~EvensongEditor() { vblank.reset(); stopTimer(); gl.detach(); presets.reset(); setLookAndFeel (nullptr); }

// ------------------------------------------------------------------ the drawing side: another thread
void EvensongEditor::newOpenGLContextCreated() { gl.setSwapInterval (0); const bool ok = ! noCard && renderer.start (gl); works = ok; if (! ok) { const std::lock_guard<std::mutex> l (troubleLock); trouble = noCard ? juce::String ("There is no graphics card, says the test.") : renderer.trouble(); hopeless = true; } haveFrame = false; }      // the screen sets the pace already (see frame)
void EvensongEditor::openGLContextClosing() { renderer.stop(); works = false; }
void EvensongEditor::renderOpenGL()
{
    const bool fresh = stage.take (drawn); haveFrame = fresh || haveFrame; const double s = gl.getRenderingScale(); juce::OpenGLHelpers::clear (col::bg); if (! haveFrame || ! works.load()) return; const auto px = [s] (int v) { return juce::roundToInt (v * s); }; renderer.draw (drawn, { px (sx), px (whole - sy - sh), px (sw), px (sh) }, fresh); juce::gl::glViewport (0, 0, px (getWidth()), px (whole)); if (fresh) ++pictures; if (renderer.trouble().isNotEmpty()) { const std::lock_guard<std::mutex> l (troubleLock); trouble = renderer.trouble(); }
}
void EvensongEditor::frame() { const double now = juce::Time::getMillisecondCounterHiRes() * 0.001; if (now - lastFrame < 0.0145) return; const double dt = lastFrame == 0 ? 0.016 : now - lastFrame; lastFrame = now; stage.tick (dt); gl.triggerRepaint(); }

// ------------------------------------------------------------------ the rest
void EvensongEditor::sync() { words.sync(); mouth.sync(); voice.sync(); for (auto* p : pages) p->sync(); }
void EvensongEditor::step (double seconds) { stage.tick (seconds); sync(); }
void EvensongEditor::open (int i) { page = juce::jlimit (0, 5, i); tabs.set (page); for (int k = 0; k < 6; ++k) pages[(size_t) k]->setVisible (k == page); stage.chosen = page == 4 ? singers.singer : -1; stage.repaint(); if (page == 4) singers.resized(); pages[(size_t) page]->sync(); }
void EvensongEditor::step1 (int by) { const bool held = proc.holdUndo; proc.pushUndo(); proc.holdUndo = proc.soundOnly = true; presets->step (by); proc.soundOnly = false; proc.holdUndo = held; presets->sync(); say ({}); if (proc.value (Chant) > 0.5f) open (1); }
juce::String EvensongEditor::pointedAt()
{
    if (! isMouseOver (true)) return {}; auto* c = getComponentAt (getMouseXYRelative()); if (c == &stage) return stage.pointed(); if (c == &chant.steps) return chant.steps.pointed(); for (; c != nullptr && c != this; c = c->getParentComponent()) if (auto* t = dynamic_cast<juce::TooltipClient*> (c)) if (t->getTooltip().isNotEmpty()) return t->getTooltip(); return {};
}
void EvensongEditor::timerCallback()
{
    sync(); presets->sync(); undoBtn.setEnabled (proc.canUndo()); redoBtn.setEnabled (proc.canRedo()); const bool on = proc.playOn.load(); playBtn.setButtonText (on ? "Stop" : "Play"); playBtn.setToggleState (on, juce::dontSendNotification);
    juce::String next = pointedAt(); if (news.isNotEmpty() && juce::Time::getMillisecondCounter() < newsUntil) next = news; if (next.isEmpty()) next = proc.about(); if (next != info) { info = next; repaint (infoArea); }
    // no card for the picture means none for the knobs either: let go of it, and the processor draws the rest of the window
    if (hopeless && gl.isAttached()) { vblank.reset(); gl.detach(); { const std::lock_guard<std::mutex> l (troubleLock); showTrouble (trouble); } repaint(); }
    if (++age == 60 && ! works.load() && gl.isAttached()) showTrouble (trouble); { const std::lock_guard<std::mutex> l (troubleLock); if (trouble.isNotEmpty() && ! troubleText.isVisible()) showTrouble (trouble); }
}
void EvensongEditor::showTrouble (const juce::String& s) { troubleText.setText ("The choir can't be drawn here. " + (s.isEmpty() ? juce::String ("The graphics card didn't answer; a newer driver usually helps.") : s) + "\nThey still sing, and everything below works.", juce::dontSendNotification); troubleText.setVisible (true); troubleText.toFront (false); }

void EvensongEditor::paint (juce::Graphics& g)
{
    if (hopeless) g.fillAll (col::bg); else { juce::RectangleList<int> around (getLocalBounds()); around.subtract (stage.getBounds()); const juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (around); g.fillAll (col::bg); }      // the stage itself is the graphics card's
    const auto top = getLocalBounds().removeFromTop (48); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1828), 0, 0, col::panel, 0, 48, false)); g.fillRect (top); g.setColour (col::line); g.drawHorizontalLine (47, 0.f, (float) getWidth()); g.drawHorizontalLine (stage.getBottom(), 0.f, (float) getWidth());
    // the name, behind a window with a candle in it
    const auto l = logoArea.toFloat(); juce::Path arch; const float x = l.getX() + 3, w = 20, y0 = l.getY() + 1, y1 = l.getBottom() - 1; arch.startNewSubPath (x, y1); arch.lineTo (x, y0 + 13); arch.quadraticTo (x + 1, y0 + 4, x + w / 2, y0); arch.quadraticTo (x + w - 1, y0 + 4, x + w, y0 + 13); arch.lineTo (x + w, y1); arch.closeSubPath(); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3a78), x, y0, juce::Colour (0xff7a2f4a), x, y1, false)); g.fillPath (arch); g.setGradientFill (juce::ColourGradient (col::accent.withAlpha (0.9f), x + w / 2, y1 - 10, juce::Colours::transparentBlack, x + w / 2 + 11, y1 - 10, true)); g.fillPath (arch); g.setColour (juce::Colour (0xfffff2c8)); g.fillEllipse (x + w / 2 - 1.8f, y1 - 15, 3.6f, 8.5f); g.setColour (juce::Colour (0xffe4dccb)); g.fillRect (x + w / 2 - 1.6f, y1 - 7, 3.2f, 7.f); g.setColour (col::text.withAlpha (0.8f)); g.strokePath (arch, juce::PathStrokeType (1.3f));
    g.setColour (col::text); g.setFont (serif (25.f)); g.drawText ("Evensong", logoArea.withTrimmedLeft (33), juce::Justification::centredLeft); sheet (g, tabArea.toFloat()); g.setColour (col::muted); g.setFont (font (13.5f)); g.drawFittedText (info, infoArea.reduced (4, 0), juce::Justification::centredLeft, 1, 0.72f);
}
void EvensongEditor::resized()
{
    auto r = getLocalBounds(); help.setBounds (r); slip.setBounds (r); auto top = r.removeFromTop (48).reduced (12, 9); logoArea = top.removeFromLeft (150); helpBtn.setBounds (top.removeFromRight (32)); top.removeFromRight (10); redoBtn.setBounds (top.removeFromRight (56)); top.removeFromRight (4); undoBtn.setBounds (top.removeFromRight (56)); top.removeFromRight (16);
    prevBtn.setBounds (top.removeFromLeft (28)); top.removeFromLeft (4); presetBox.setBounds (top.removeFromLeft (juce::jmin (250, getWidth() / 5))); top.removeFromLeft (4); nextBtn.setBounds (top.removeFromLeft (28)); top.removeFromLeft (18); conjureBtn.setBounds (top.removeFromLeft (86)); top.removeFromLeft (18); playBtn.setBounds (top.removeFromLeft (64)); top.removeFromLeft (4); phraseBox.setBounds (top.removeFromLeft (juce::jlimit (60, 150, top.getWidth() - 148))); top.removeFromLeft (10); audio.setBounds (top.removeFromLeft (69)); top.removeFromLeft (4); notes.setBounds (top.removeFromLeft (65));
    const int extra = juce::jmax (0, getHeight() - 720), panels = 236 + extra / 6, wordsH = 82 + extra / 24; r.removeFromBottom (3); infoArea = r.removeFromBottom (23).reduced (12, 0); lamps.setBounds (infoArea.removeFromRight (252)); auto keys = r.removeFromBottom (60).reduced (10, 2); keyboard.setBounds (keys); keyboard.setKeyWidth (juce::jmax (12.f, (float) keyboard.getWidth() / 43.01f)); auto low = r.removeFromBottom (panels).reduced (10, 4); auto w = r.removeFromBottom (wordsH + 8).reduced (10, 4); words.setBounds (w); stage.setBounds (r); troubleText.setBounds (r); sx = r.getX(); sy = r.getY(); sw = r.getWidth(); sh = r.getHeight(); whole = getHeight();
    mouth.setBounds (low.removeFromLeft (juce::jmin (low.getHeight() + 14, low.getWidth() / 5))); low.removeFromLeft (8); voice.setBounds (low.removeFromLeft (juce::jlimit (380, 520, getWidth() * 33 / 100))); low.removeFromLeft (8); tabArea = low; auto t = low.reduced (8, 7); tabs.setBounds (t.removeFromTop (26)); t.removeFromTop (5); for (auto* p : pages) p->setBounds (t); if (help.isVisible()) help.toFront (false); if (slip.isVisible()) slip.toFront (false);
    if (ready && remembers) { settings.setValue ("width", getWidth()); settings.setValue ("height", getHeight()); } repaint();
}
juce::AudioProcessorEditor* EvensongProcessor::createEditor() { return new EvensongEditor (*this); }
