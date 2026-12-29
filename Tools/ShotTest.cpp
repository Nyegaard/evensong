// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline check of the whole plugin: a pretend host and mouse, saving, undo, and pictures of the window, drawn by the real graphics
// card in a window nobody sees.
// Usage: ShotTest <part> <folder>   parts: playing, saving, song, take, window, pictures, faces, screen, demos
#include <ctime>
#include <set>
#include "../Source/PluginEditor.h"
#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
 #undef far
 #undef near
#endif
using namespace ev;

struct Head : juce::AudioPlayHead
{
    double bpm = 120, ppq = 0; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; }
};
static constexpr double sr = 48000.0; static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); fails += ok ? 0 : 1; }
static void pump (int ms = 40) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static juce::MidiMessage on (int n, float v = 0.8f) { return juce::MidiMessage::noteOn (1, n, v); }
static juce::MidiMessage off (int n) { return juce::MidiMessage::noteOff (1, n); }
static juce::String say (const char* f, double a, double b = 0) { return juce::String::formatted (f, a, b); }

struct Rig
{
    std::unique_ptr<EvensongProcessor> own { std::make_unique<EvensongProcessor>() }; EvensongProcessor& proc { *own }; Head head; bool finite = true; double peak = 0; std::vector<float> l, r; std::vector<juce::MidiMessage> sent;
    Rig() { proc.setPlayHead (&head); proc.setPlayConfigDetails (0, 2, sr, 256); proc.prepareToPlay (sr, 256); proc.seed (7); }
    void run (double seconds, std::vector<juce::MidiMessage> in = {})
    {
        juce::AudioBuffer<float> buf (2, 256); for (int left = (int) (seconds * sr / 256 + 0.999); left > 0; --left)
        {
            juce::MidiBuffer m; for (const auto& x : in) m.addEvent (x, 0); in.clear(); proc.processBlock (buf, m); for (const auto x : m) { auto q = x.getMessage(); q.setTimeStamp (((double) l.size() + x.samplePosition) / sr); sent.push_back (q); } if (head.playing) head.ppq += 256 * head.bpm / 60 / sr;
            for (int i = 0; i < 256; ++i) { const float a = buf.getSample (0, i), b = buf.getSample (1, i); finite = finite && std::isfinite (a) && std::isfinite (b); peak = std::max (peak, (double) std::max (std::abs (a), std::abs (b))); l.push_back (a); r.push_back (b); }
        }
    }
    void clear() { l.clear(); r.clear(); peak = 0; }
    void quiet() { proc.playOn = false; proc.panicRequest = true; run (0.1); clear(); }
    double db (double from, double to) const { const auto a = (size_t) (from * sr), b = std::min (l.size(), (size_t) (to * sr)); double s = 0; for (size_t i = a; i < b; ++i) s += 0.5 * (l[i] * l[i] + r[i] * r[i]); return 10 * std::log10 (s / (double) std::max<size_t> (1, b - std::min (a, b)) + 1e-12); }
};
static void writeWav (const juce::File& f, const std::vector<float>& l, const std::vector<float>& r)
{
    f.deleteFile(); juce::AudioBuffer<float> b (2, (int) l.size()); b.copyFrom (0, 0, l.data(), (int) l.size()); b.copyFrom (1, 0, r.data(), (int) r.size()); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static void writePng (const juce::File& f, const juce::Image& img) { f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (img, o); }
static int presetNamed (const char* name) { for (int i = 0; i < (int) presets().size(); ++i) if (juce::String (presets()[(size_t) i].name) == name) return i; check (false, juce::String ("no preset ") + name); return 0; }

struct Mouse
{
    juce::MouseEvent make (juce::Component& c, juce::Point<float> p, juce::Point<float> down, int clicks = 1, juce::ModifierKeys m = juce::ModifierKeys::leftButtonModifier) { const auto t = juce::Time::getCurrentTime(); return { juce::Desktop::getInstance().getMainMouseSource(), p, m, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &c, &c, t, down, t, clicks, p.getDistanceFrom (down) > 3 }; }
    void drag (juce::Component& c, std::vector<juce::Point<float>> way, juce::ModifierKeys m = juce::ModifierKeys::leftButtonModifier) { c.mouseDown (make (c, way[0], way[0], 1, m)); for (size_t i = 1; i < way.size(); ++i) c.mouseDrag (make (c, way[i], way[0], 1, m)); c.mouseUp (make (c, way.back(), way[0], 1, m)); }
    void click (juce::Component& c, juce::Point<float> p) { drag (c, { p }); }
};
template <class T> static std::vector<T*> all (juce::Component& c) { std::vector<T*> v; if (auto* t = dynamic_cast<T*> (&c)) v.push_back (t); for (auto* k : c.getChildren()) for (auto* t : all<T> (*k)) v.push_back (t); return v; }
static void press (juce::Component& c, const juce::String& text) { for (auto* b : all<juce::TextButton> (c)) if (b->getButtonText() == text) { b->triggerClick(); pump (60); return; } check (false, "no button " + text); }

// behind all the other windows, so that a check doesn't get in anybody's way
static void behind (juce::Component& c)
{
   #ifdef _WIN32
    SetWindowPos ((HWND) c.getWindowHandle(), HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
   #else
    juce::ignoreUnused (c);
   #endif
}
// a graphics card with a window nobody sees, and a picture to draw on
struct Card
{
    juce::String name; unsigned fbo = 0, tex = 0; int w = 0, h = 0; bool ok = false; juce::Component holder; std::unique_ptr<juce::OpenGLContext> gl; Renderer renderer; Frame frame;
    // JUCE's own context does the drawing, on a window far off the screen
    struct Draw : juce::OpenGLRenderer { Card& c; explicit Draw (Card& q) : c (q) {} void newOpenGLContextCreated() override { c.ok = c.renderer.start (*c.gl); c.name = reinterpret_cast<const char*> (juce::gl::glGetString (juce::gl::GL_RENDERER)); c.ready = true; } void renderOpenGL() override {} void openGLContextClosing() override { c.renderer.stop(); } } draw { *this }; std::atomic<bool> ready { false };
    Card()
    {
        gl = std::make_unique<juce::OpenGLContext>(); gl->setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2); gl->setRenderer (&draw); gl->setComponentPaintingEnabled (false); gl->setContinuousRepainting (false); holder.setBounds (-3000, -3000, 64, 64); holder.setVisible (true); holder.addToDesktop (juce::ComponentPeer::windowIsTemporary); behind (holder); gl->attachTo (holder); for (int i = 0; i < 100 && ! ready; ++i) pump (50); if (! ok) std::printf ("      %s\n", renderer.trouble().toRawUTF8());
    }
    ~Card() { gl->detach(); }
    juce::Image picture (evui::Stage& s, int a, int b, double* ms = nullptr)
    {
        juce::Image img (juce::Image::RGB, a, b, false, juce::SoftwareImageType()); s.take (frame); gl->executeOnGLThread ([&] (juce::OpenGLContext&)
        {
            using namespace juce::gl; if (a != w || b != h) { w = a; h = b; if (fbo == 0) { glGenFramebuffers (1, &fbo); glGenTextures (1, &tex); } glBindTexture (GL_TEXTURE_2D, tex); glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glBindFramebuffer (GL_FRAMEBUFFER, fbo); glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0); }
            glBindFramebuffer (GL_FRAMEBUFFER, fbo); glFinish(); const auto t = juce::Time::getMillisecondCounterHiRes(); renderer.draw (frame, { 0, 0, w, h }, true); glFinish(); if (ms) *ms = juce::Time::getMillisecondCounterHiRes() - t; std::vector<std::uint8_t> px ((size_t) (w * h * 4)); glPixelStorei (GL_PACK_ALIGNMENT, 1); glReadPixels (0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); glBindFramebuffer (GL_FRAMEBUFFER, 0);
            juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const auto* q = &px[(size_t) (((h - 1 - y) * w + x) * 4)]; d.setPixelColour (x, y, juce::Colour (q[0], q[1], q[2])); }
        }, true); return img;
    }
};
struct Window
{
    Rig& r; std::unique_ptr<EvensongEditor> ed; Mouse m;
    explicit Window (Rig& q) : r (q), ed ((EvensongEditor::remembers = EvensongEditor::draws = false, std::make_unique<EvensongEditor> (q.proc))) { pump (40); go (0.3); }
    void go (double seconds) { for (double s = 0; s < seconds; s += 1 / 60.0) { r.run (1 / 60.0); ed->step (1 / 60.0); } }
    void shot (Card& card, const juce::File& f, float scale = 1.f) { pump (45); const auto a = (ed->stageArea().toFloat() * scale).toNearestInt(); juce::Image img (juce::Image::RGB, juce::roundToInt ((float) ed->getWidth() * scale), juce::roundToInt ((float) ed->getHeight() * scale), true, juce::SoftwareImageType()); { juce::Graphics g (img); g.drawImageAt (card.picture (ed->choir(), a.getWidth(), a.getHeight()), a.getX(), a.getY()); g.drawImageAt (ed->createComponentSnapshot (ed->getLocalBounds(), false, scale), 0, 0); } writePng (f, img); }
};

static void playing()
{
    Rig r; r.run (0.5); check (r.peak == 0, "nothing sounds by itself"); r.run (1, { on (57) }); check (r.db (0.7, 1.4) > -45, "a key sounds"); r.run (12, { off (57) }); check (r.db (12.5, 13) < -75, say ("and stops (%.0f dB)", r.db (12.5, 13)));
    for (int p = 0; p < kPhrases; ++p) { r.quiet(); r.run (9); r.clear(); r.proc.phrase = p; r.proc.playOn = true; r.run (8.5); const double a = r.db (0, 4), b = r.db (4.2, 8.2); r.proc.playOn = false; r.run (12); check (a > -40 && b > -44 && r.db (19.5, 20) < -70, "Play: " + kPhraseNames[p] + say (" (%.0f, %.0f dB), and Stop stops it", a, b)); }
    r.quiet(); r.run (12); r.clear(); r.proc.phrase = SlowChords; r.proc.setNonRealtime (true); r.proc.playOn = true; r.run (1); check (r.peak < 1e-3, "Play stays out of an export"); r.proc.setNonRealtime (false); r.proc.playOn = false; r.quiet();
    juce::AudioBuffer<float> none (2, 0); juce::MidiBuffer some; some.addEvent (on (60), 0); r.proc.processBlock (none, some); juce::AudioBuffer<float> big (2, 5000); some.clear(); some.addEvent (on (62), 4999); some.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 100); some.addEvent (juce::MidiMessage::channelPressureChange (1, 127), 200); some.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 300); some.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 301); some.addEvent (juce::MidiMessage::controllerEvent (1, 123, 0), 4999); r.proc.processBlock (big, some);
    for (double rate : { 22050.0, 44100.0, 96000.0, 192000.0 }) { r.proc.prepareToPlay (rate, 512); r.run (0.5, { on (96), on (24) }); } check (r.finite && r.peak <= 1.0, "odd blocks and every usual rate: real numbers, never above full level");
    // stopped in the middle of a note and started again: nothing of that note may be left. What there is, at -92 dB, is the grit waking up, and it is there without a note too
    { Rig q; double worst = 0; juce::String who = "none"; for (int i = 0; i < (int) presets().size(); ++i) { q.proc.setCurrentProgram (i); q.run (0.2); q.run (1.4, { on (50), on (57) }); q.proc.prepareToPlay (sr, 256); q.clear(); q.run (0.5); if (q.peak > worst) { worst = q.peak; who = presets()[(size_t) i].name; } } check (worst < 5.6e-5, say ("stopped in mid-note and started again: silence (%.0f dB, ", 20 * std::log10 (worst + 1e-12)) + who + ")"); }
    // the four lowest keys change the verse, make no sound
    Rig v; v.proc.setCurrentProgram (presetNamed ("Evensong")); v.run (0.3); v.clear(); v.run (0.5, { on (14) }); check (v.peak < 1e-4 && v.proc.engine().verseNow.load() >= 0, "a verse key makes no sound"); v.run (0.5, { off (14), on (60) }); check (v.proc.engine().verseNow.load() == 2, say ("and the choir sings verse %.0f", v.proc.engine().verseNow.load() + 1.0));
    // swapping sounds while keys are held: nobody is left hanging, and it doesn't bang
    Rig s; s.run (0.5, { on (57), on (60), on (64) }); double worst = 0; for (int i = 0; i < s.proc.getNumPrograms(); ++i) { s.proc.setCurrentProgram (i); s.run (0.25); worst = std::max (worst, s.peak); } check (s.finite && worst < 1.0, say ("every sound in turn with the keys held down: peak %.2f", worst)); s.run (0.2); check (s.proc.engine().throatsNow.load() > 0, "and they still sing at the end"); s.run (0.1, { off (57), off (60), off (64) }); s.proc.setCurrentProgram (0); s.run (4); check (s.proc.engine().throatsNow.load() == 0, "everybody stops when the keys are let go");
    // Sing ahead tells the host
    s.proc.dial (Ahead)->put (1); pump (60); check (std::abs (s.proc.getLatencySamples() - Engine::kAhead * sr) < 3, say ("Sing ahead reports %.0f samples", s.proc.getLatencySamples()));
}
static void saving()
{
    Rig a; a.proc.setCurrentProgram (presetNamed ("Stuck Record")); a.proc.edit ([] (Patch& p) { p.verse[1].text = juce::String::fromUTF8 ("bl\xc3\xa5" "b\xc3\xa6" "r og r\xc3\xb8mme").toStdString(); p.verse[1].english = false; p.verse[2].lane.step[3] = { Sing, 3, -2, 5, 0.4f }; p.v[Effort] = 0.77f; }); juce::MemoryBlock m; a.proc.getStateInformation (m); Rig b; b.proc.setStateInformation (m.getData(), (int) m.getSize()); const auto p = a.proc.patch(), q = b.proc.patch(); bool same = p.verse == q.verse; double far = 0; for (size_t i = 0; i < kParams; ++i) far = std::max (far, (double) std::abs (p.v[i] - q.v[i])); check (same && far < 1e-3, say ("saved and opened again: the same, knobs within %.5f", far)); check (b.proc.getCurrentProgram() == a.proc.getCurrentProgram() && ! b.proc.canUndo(), "it remembers which sound it came from, and there is nothing to undo");
    b.proc.setStateInformation ("rubbish", 7); check (b.proc.patch().verse == q.verse, "rubbish changes nothing");
    // undo
    Rig u; const auto start = u.proc.patch(); u.proc.dial (Growl)->begin(); u.proc.dial (Growl)->put (0.6f); u.proc.dial (Growl)->end(); u.proc.setCurrentProgram (5); u.proc.edit ([] (Patch& x) { x.verse[0].text = "hello"; }); u.proc.conjure(); int n = 0; while (u.proc.undo()) ++n; check (n == 4 && u.proc.patch() == start && u.proc.getCurrentProgram() == 0, say ("%.0f steps back to where it began", n)); n = 0; while (u.proc.redo()) ++n; check (n == 4 && ! (u.proc.patch() == start), say ("and %.0f forward", n));
    // what the host sees
    int bad = 0; for (auto* x : u.proc.getParameters()) { for (float v : { 0.f, 0.31f, 0.77f, 1.f }) { x->setValue (v); const float w = x->getValue(); const auto t = x->getCurrentValueAsText(); x->setValue (x->getValueForText (t)); if (std::abs (x->getValue() - w) > 0.03f) { if (++bad < 6) std::printf ("      %s: %s\n", x->getName (40).toRawUTF8(), t.toRawUTF8()); } } } check (bad == 0, say ("every setting can be typed as it is written (%.0f can't)", bad));
}
static void window()
{
    Rig r; Window w (r); auto& s = w.ed->choir(); auto& p = r.proc; const float pan = p.value (singerParam (4, SPan)), far = p.value (singerParam (4, SFar)); const auto at = s.mouthOf (4); w.m.drag (s, { at, at + juce::Point<float> (-60, -20), at + juce::Point<float> (-90, -40) }); check (p.value (singerParam (4, SPan)) < pan - 0.05f && p.value (singerParam (4, SFar)) > far + 0.05f, "a singer can be dragged"); check (p.undo() && std::abs (p.value (singerParam (4, SPan)) - pan) < 1e-4, "and put back"); w.go (0.6);
    w.m.click (s, s.mouthOf (6)); pump(); check (s.chosen == 6 && all<evui::SingerPage> (*w.ed)[0]->isVisible(), "clicking one opens their page");
    w.ed->open (1); auto& st = all<evui::ChantPage> (*w.ed)[0]->steps; const float cw = ((float) st.getWidth() - 46) / 16, mid = ((float) st.getHeight() - 66) / 2; const auto cell = [&] (int i, float y) { return juce::Point<float> (46 + cw * ((float) i + 0.5f), y); }; p.edit ([] (Patch& q) { q.verse[0].lane = {}; }); w.m.click (st, cell (2, mid)); check (p.words (0).lane.step[2].kind == Sing && p.words (0).lane.step[2].move == 0, "a click makes a step"); w.m.drag (st, { cell (4, mid), cell (5, mid), cell (6, mid) }); check (p.words (0).lane.step[4].kind == Sing && p.words (0).lane.step[5].kind == Hold && p.words (0).lane.step[6].kind == Hold && p.words (0).lane.step[7].kind == Rest, "dragging sideways holds it"); w.m.drag (st, { cell (2, mid), cell (2, mid - 30), cell (2, 2) }); check (p.words (0).lane.step[2].move > 4, "dragging up moves the note"); w.m.click (st, cell (4, mid)); check (p.words (0).lane.step[4].kind == Rest && p.words (0).lane.step[5].kind == Rest, "another click takes it away, with what it held"); int n = 0; while (n < 20 && p.undo()) ++n; check (n >= 5 && n <= 7, say ("each of these was one step to undo (%.0f)", n));
    auto& pad = *all<evui::MouthPad> (*w.ed)[0]; r.run (0.4, { on (57) }); pad.mouseDown (w.m.make (pad, { 40, 60 }, { 40, 60 })); check (p.value (Lead) > 0.99f && p.value (MouthX) < 0.3f, "dragging in the mouth leads it"); pad.mouseUp (w.m.make (pad, { 40, 60 }, { 40, 60 })); check (p.value (Lead) < 0.01f, "letting go gives it back to the words");
    auto& words = *all<evui::WordsPanel> (*w.ed)[0]; p.edit ([] (Patch& q) { q.verse[0].english = true; }); pump (80); words.box.setText ("one-two buckle my shoe", true); pump (50); if (p.words (0).text != "one-two buckle my shoe") std::printf ("      %d %s | %s\n", words.verse(), p.words (0).text.c_str(), words.box.getText().toRawUTF8()); check (p.words (0).text == "one-two buckle my shoe" && p.syllables (0).size() == 6, say ("typing changes the words (%.0f syllables)", (double) p.syllables (0).size())); p.jump (3); r.run (0.3, { off (57), on (60) }); check (p.engine().wordNow.load() == 3, "and the next key can start anywhere");
    {   // a word said another way, through the card; a mark; solo and mute under a singer's name; < and >
        p.edit ([] (Patch& q) { q.v[Chant] = 0; q.verse[0].text = "Siobhan sings"; }); auto& card = w.ed->card(); const auto was = p.syllables (0).size(); words.askWord (0); check (card.isVisible() && card.box.getText() == "siobhan", "the card asks how the word is said"); card.box.setText ("shiv-awn", true); r.run (1); for (auto* b : all<juce::TextButton> (card)) if (b->getButtonText() == "Hear it") b->onClick(); r.clear(); r.run (0.5); check (r.db (0.1, 0.4) > -45 && p.own().size() == 1, "Hear it sings it"); card.close (false); check (p.own().empty() && p.syllables (0).size() == was && ! EvensongProcessor::wordBook().existsAsFile(), "Cancel leaves everything as it was"); r.run (2); words.askWord (0); card.box.setText ("shiv-awn", true); card.close (true); check (p.own().size() == 1 && p.syllables (0).size() == 3 && EvensongProcessor::wordBook().existsAsFile(), "Done keeps it"); words.askWord (0); check (card.box.getText() == "shiv-awn", "and the card knows it the next time"); for (auto* b : all<juce::TextButton> (card)) if (b->getButtonText() == "The ordinary way") b->onClick(); check (p.own().empty() && ! card.isVisible(), "The ordinary way"); int k = 0; while (p.undo() && p.own().empty() && k < 5) ++k; check (p.own().size() == 1, "undo brings it back"); p.edit ([] (Patch& q) { q.said.clear(); }); EvensongProcessor::wordBook().deleteFile();
        words.askBar (1); card.box.setText ("3.2", true); card.close (true); check (p.marked().size() == 1 && std::abs (p.marked()[0].beat - 9) < 1e-9 && p.marked()[0].word == 1, "a syllable tied to bar 3, beat 2"); words.askBar (1); card.box.setText ("nonsense", true); card.close (true); check (p.marked().size() == 1, "nonsense isn't a bar");
        s.mouseMove (w.m.make (s, s.mouthOf (2), s.mouthOf (2))); juce::Point<float> solo, mute; const auto below = s.mouthOf (2); for (float y = below.y; y < (float) s.getHeight(); y += 2) for (float x = below.x - 120; x < below.x + 120; x += 2) { s.mouseMove (w.m.make (s, s.mouthOf (2), s.mouthOf (2))); s.mouseMove (w.m.make (s, { x, y }, { x, y })); const auto t = s.pointed(); if (t.startsWith ("S:")) solo = { x, y }; if (t.startsWith ("M:")) mute = { x, y }; } const auto hits = [&] (juce::Point<float> at2) { s.mouseMove (w.m.make (s, s.mouthOf (2), s.mouthOf (2))); s.mouseMove (w.m.make (s, at2, at2)); w.m.click (s, at2); }; hits (solo); check (p.value (Solo0 + 2) > 0.5f, "S under the name"); hits (mute); check (p.value (Mute0 + 2) > 0.5f, "M under the name"); check (p.undo() && p.value (Mute0 + 2) < 0.5f, "and undo"); hits (solo); check (p.value (Solo0 + 2) < 0.5f, "S again: everybody"); s.mouseDoubleClick (w.m.make (s, s.mouthOf (6), s.mouthOf (6), 2)); check (p.value (Solo0 + 6) > 0.5f && ! p.heard (0), "a double-click is a solo"); s.mouseDoubleClick (w.m.make (s, s.mouthOf (6), s.mouthOf (6), 2)); check (p.heard (0), "and back");
        const int from = p.getCurrentProgram(); const auto before = p.patch(); w.ed->step1 (1); check (p.getCurrentProgram() == (from + 1) % p.getNumPrograms() && p.marked().size() == 1, "> takes the next sound, the marks stay"); w.ed->step1 (-1); w.ed->step1 (-1); check (p.getCurrentProgram() == (from - 1 + p.getNumPrograms()) % p.getNumPrograms(), "< the one before"); p.undo(); p.undo(); p.undo(); check (p.patch() == before, "one step back for each"); p.edit ([] (Patch& q) { q.marks.clear(); });
    }
    press (*w.ed, "New rhythm"); check (p.value (Chant) > 0.5f, "New rhythm turns the chant on"); press (*w.ed, "Conjure"); r.run (0.5); check (r.finite, "Conjure"); press (*w.ed, "Play"); r.run (3); check (r.db ((double) r.l.size() / sr - 2, 1e9) > -45, "Play plays it"); press (*w.ed, "?"); check (all<evui::HelpOverlay> (*w.ed)[0]->isVisible(), "help opens");
    int none = 0; for (auto* d : all<evui::Dial> (*w.ed)) none += d->getTooltip().isEmpty(); check (none == 0, "every knob explains itself");
    juce::Image img (juce::Image::ARGB, w.ed->getWidth(), w.ed->getHeight(), true, juce::SoftwareImageType()); const auto t = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 10; ++i) { juce::Graphics g (img); w.ed->paintEntireComponent (g, false); } std::printf ("      painting the whole window: %.1f ms\n", (juce::Time::getMillisecondCounterHiRes() - t) / 10);
}
static void pictures (const juce::File& dir)
{
    Card c; check (c.ok, "the graphics card draws them: " + c.name); if (! c.ok) return;
    { Rig r; Window w (r); w.go (0.6); w.shot (c, dir.getChildFile ("w1-silent.png")); r.run (0.05, { on (45), on (57), on (60), on (64) }); w.go (1.2); w.shot (c, dir.getChildFile ("w2-chord.png")); double ms = 0; c.picture (w.ed->choir(), 1360, 400, &ms); std::printf ("      one picture of the choir: %.1f ms\n", ms); }
    { Rig r; r.proc.setCurrentProgram (presetNamed ("Vocal Chops")); Window w (r); r.run (0.05, { on (57), on (60), on (64) }); w.go (1.65); w.shot (c, dir.getChildFile ("w3-chant.png")); w.ed->open (2); w.go (0.1); w.shot (c, dir.getChildFile ("w4-movers.png")); w.ed->open (3); w.go (0.1); w.shot (c, dir.getChildFile ("w5-sound.png")); w.ed->open (4); w.go (0.1); w.shot (c, dir.getChildFile ("w6-singers.png")); press (*w.ed, "?"); w.shot (c, dir.getChildFile ("w7-help.png")); }
    { Rig r; r.proc.setCurrentProgram (presetNamed ("Silent Night")); Window w (r); w.ed->setSize (1100, 720); r.run (0.05, { on (60) }); w.go (1); w.shot (c, dir.getChildFile ("w8-small.png")); w.ed->setSize (1920, 1100); w.go (0.3); w.shot (c, dir.getChildFile ("w9-large.png")); }
    { Rig r; r.proc.edit ([] (Patch& p) { p.verse[0].text = "Bjarne and Siobhan walk home in the evening, Siobhan sings and Bjarne carries the lantern"; p.verse[0].english = true; p.marks = { { 16, 0, 3 }, { 34, 0, 11 } }; }); r.proc.teach ("Siobhan", "shiv-awn", true); r.proc.teach ("Bjarne", "byar-neh", true); Window w (r); auto& s = w.ed->choir(); r.head.playing = true; r.head.ppq = 16; r.run (0.05, { on (45), on (57), on (60), on (64) }); w.go (1.2); r.head.playing = false; w.m.click (s, s.mouthOf (2)); r.proc.dial (Mute0 + 4)->put (1); r.proc.dial (Mute0 + 5)->put (1); w.go (0.5); s.mouseMove (w.m.make (s, s.mouthOf (6), s.mouthOf (6))); w.go (0.1); w.shot (c, dir.getChildFile ("w10-song.png")); all<evui::WordsPanel> (*w.ed)[0]->askWord (3); w.shot (c, dir.getChildFile ("w11-word.png")); w.ed->card().close (false); r.proc.dial (Solo0 + 2)->put (1); w.ed->setSize (1100, 720); w.go (0.6); w.shot (c, dir.getChildFile ("w12-solo.png")); press (*w.ed, "?"); w.shot (c, dir.getChildFile ("w13-help.png")); }
}
static void faces (const juce::File& dir)
{
    Card c; if (! c.ok) { check (false, "no graphics card"); return; }
    int k = 0; for (const char* word : { "aah", "ee", "ooh", "mm" }) { Rig r; r.proc.edit ([&] (Patch& p) { p.verse[0].text = word; p.v[Place] = (float) (k == 0 ? 3 : k == 1 ? 2 : k == 2 ? 5 : 4); }); Window w (r); r.run (0.05, { on (45), on (57), on (60), on (64) }); w.go (1.2); writePng (dir.getChildFile ("f" + juce::String (k++) + ".png"), c.picture (w.ed->choir(), 1360, 420)); }
    Rig r; r.proc.setCurrentProgram (presetNamed ("Diva")); r.proc.dial (Place)->put (0); Window w (r); r.run (0.05, { on (76) }); w.go (1.2); writePng (dir.getChildFile ("f4.png"), c.picture (w.ed->choir(), 1360, 420)); r.proc.dial (Place)->put (1); w.go (0.2); writePng (dir.getChildFile ("f5.png"), c.picture (w.ed->choir(), 1360, 420));
}
// seconds of processor time so far
static double worked()
{
   #ifdef _WIN32
    FILETIME a, b, k, u; GetProcessTimes (GetCurrentProcess(), &a, &b, &k, &u); return ((double) k.dwLowDateTime + (double) u.dwLowDateTime + ((double) k.dwHighDateTime + (double) u.dwHighDateTime) * 4294967296.0) / 1e7;
   #else
    return (double) std::clock() / CLOCKS_PER_SEC;
   #endif
}
// the real window on the real screen, for a few seconds, behind the others: does it draw, how often, what does it cost, and does it survive being opened again
static void screen (const juce::File& dir)
{
    EvensongEditor::remembers = false; EvensongEditor::draws = true; Rig r; r.run (0.3, { on (45), on (57), on (64) }); const auto busy = [] { return worked(); };
    { const double cpu = busy(), t0 = juce::Time::getMillisecondCounterHiRes(); while (juce::Time::getMillisecondCounterHiRes() - t0 < 2000) { r.run (0.01); pump (10); } std::printf ("      without a window: %.0f%% of a core\n", (busy() - cpu) / 2 * 100); }
    for (int round = 0; round < 3; ++round)
    {
        auto ed = std::make_unique<EvensongEditor> (r.proc); struct Around : juce::Component { Around() { setOpaque (true); } void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); } } around; around.setBounds (60, 60, ed->getWidth(), ed->getHeight()); around.addAndMakeVisible (*ed); around.addToDesktop (juce::ComponentPeer::windowIsTemporary); behind (around); around.setVisible (true); pump (1200); const int first = ed->pictures; const double cpu = busy(), t0 = juce::Time::getMillisecondCounterHiRes(); while (juce::Time::getMillisecondCounterHiRes() - t0 < 2500) { r.run (0.01); pump (10); } const double t = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001; check (ed->pictures - first > 40, say ("%.0f pictures a second, %.0f%% of a core for sound and window together", (ed->pictures - first) / t, (busy() - cpu) / t * 100));
       #ifdef _WIN32
        if (round == 0) { const auto win = (HWND) around.getWindowHandle(); RECT q; GetClientRect (win, &q); const int w = q.right, h = q.bottom; HDC dc = GetDC (win), mem = CreateCompatibleDC (dc); HBITMAP bmp = CreateCompatibleBitmap (dc, w, h); SelectObject (mem, bmp); PrintWindow (win, mem, 3); /* only ever this window, never the screen */ BITMAPINFO bi {}; bi.bmiHeader.biSize = sizeof (BITMAPINFOHEADER); bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; std::vector<std::uint8_t> px ((size_t) (w * h * 4)); GetDIBits (mem, bmp, 0, (UINT) h, px.data(), &bi, DIB_RGB_COLORS); juce::Image img (juce::Image::RGB, w, h, false, juce::SoftwareImageType()); { juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const auto* p = &px[(size_t) ((y * w + x) * 4)]; d.setPixelColour (x, y, juce::Colour (p[2], p[1], p[0])); } } DeleteObject (bmp); DeleteDC (mem); ReleaseDC (win, dc); writePng (dir.getChildFile ("screen.png"), img); }
       #endif
        ed.reset(); around.removeFromDesktop(); pump (100);
    }
}
// a computer that can't draw the choir: does the window say so, and does the rest of it still work? Once as it is here, once as if there were no card
static void without (const juce::File& dir)
{
    for (const bool none : { false, true })
    {
        EvensongEditor::remembers = false; EvensongEditor::draws = true; EvensongEditor::noCard = none; Rig r; auto ed = std::make_unique<EvensongEditor> (r.proc); ed->setTopLeftPosition (60, 60); ed->addToDesktop (juce::ComponentPeer::windowIsTemporary); behind (*ed); ed->setVisible (true); for (int i = 0; i < 40; ++i) { r.run (0.01); pump (50); }
        juce::String said; for (auto* l : all<juce::Label> (*ed)) if (l->isVisible() && l->getText().contains ("can't be drawn")) said = l->getText().replace ("\n", " "); const int drew = ed->pictures; std::printf ("      %s, %d pictures. %s\n", none ? "no card" : "as it is", drew, said.toRawUTF8());
        check (none ? drew == 0 && said.isNotEmpty() : drew > 0 || said.isNotEmpty(), drew > 0 ? "the choir is drawn" : "it can't be drawn, and the window says so"); if (drew == 0) { const auto img = ed->createComponentSnapshot (ed->getLocalBounds()); writePng (dir.getChildFile (none ? "without.png" : "as-it-is.png"), img); std::set<juce::uint32> colours; for (int y = 430; y < img.getHeight(); y += 3) for (int x = 0; x < img.getWidth(); x += 3) colours.insert (img.getPixelAt (x, y).getARGB()); check (colours.size() > 100, "the knobs are there"); }
        r.run (0.4, { on (57) }); check (r.db (r.l.size() / sr - 0.3, r.l.size() / sr) > -45, "and they sing"); press (*ed, "?"); ed.reset(); pump (50);
    }
    EvensongEditor::noCard = false; EvensongEditor::draws = false;
}
static void carol (const juce::File& dir)
{
    Rig r; r.proc.setCurrentProgram (presetNamed ("Carol of the Bells")); r.proc.phrase = Fits; r.head.bpm = 120; r.proc.playOn = true; const int words = (int) read (r.proc.words (0).text, false).size(); int last = -1, sung = 0;
    while (r.l.size() < (size_t) (23.7 * sr)) { r.run (0.01); if (const int w = r.proc.engine().wordNow; w != last) { last = w; ++sung; } } check (words == 95 && sung == 95 && last == 94, say ("every note of the carol has its own syllable (%.0f of %.0f)", sung, words)); r.proc.playOn = false; r.run (4.5); writeWav (dir.getChildFile ("Carol.wav"), r.l, r.r);
    Rig h; h.proc.setCurrentProgram (presetNamed ("Sanctus")); h.proc.phrase = Fits; h.head.bpm = 109; h.proc.playOn = true; const int holy = (int) read (h.proc.words (0).text, false).size(); last = -1; sung = 0;
    while (h.l.size() < (size_t) (17.4 * sr)) { h.run (0.01); if (const int w = h.proc.engine().wordNow; w != last) { last = w; ++sung; } } check (holy == 8 && sung == 8 && last == 7, say ("every chord of Sanctus has its own syllable (%.0f of %.0f)", sung, holy)); h.proc.playOn = false; h.run (4); writeWav (dir.getChildFile ("Sanctus.wav"), h.l, h.r);
}
static void midi (const juce::File& dir)
{
    const auto drum = [] (int ch, int n, float v = 0.9f) { return juce::MidiMessage::noteOn (ch, n, v); };
    // in
    { Rig r; r.run (0.3); r.clear(); r.run (0.5, { drum (16, 36), drum (10, 38), drum (10, 42) }); auto& h = r.proc.engine().hits; check (r.peak == 0 && h[0] == 1 && h[1] == 1 && h[2] == 1 && r.sent.empty() && ! r.proc.keys.isNoteOnForChannels (0xffff, 36), "drums are heard, not sung"); }
    { const auto after = [&] (int mode, std::vector<juce::MidiMessage> hit) { Rig r; r.proc.edit ([] (Patch& p) { p.verse[0].text = "one two three four five six"; }); r.proc.dial (Drums)->put ((float) mode); r.run (0.5, { on (57), on (60), on (64) }); for (int i = 0; i < 3; ++i) r.run (0.4, hit); return r.proc.engine().wordNow.load(); };
      check (after (OnlyNod, { drum (16, 36) }) == 0 && after (KickSings, { drum (16, 36) }) == 3 && after (KickSings, { drum (16, 38) }) == 0 && after (SnareToo, { drum (16, 38) }) == 3 && after (EveryDrum, { drum (10, 42) }) == 3, "each hit sings the next syllable, for the drums you chose"); check (after (KickSings, { drum (16, 36), drum (10, 36) }) == 3, "one kick on both channels counts once"); check (after (KickSings, { on (67), drum (16, 36) }) == 3, "a key together with a kick is one syllable"); }
    { const auto take = [&] (float duck, bool kick) { Rig r; r.proc.dial (Duck)->put (duck); r.run (1.5, { on (57), on (60), on (64) }); r.clear(); if (kick) r.run (1.0, { drum (16, 36, 1.f) }); else r.run (1.0); return r; }; auto a = take (0, false), b = take (0, true), c = take (1, true); check (a.l == b.l, "with Duck at zero a kick changes nothing in the sound"); check (c.db (0.02, 0.05) < a.db (0.02, 0.05) - 20 && std::abs (c.db (0.8, 1) - a.db (0.8, 1)) < 0.5, say ("Duck: %.0f dB at the kick, %.1f dB later", c.db (0.02, 0.05) - a.db (0.02, 0.05), c.db (0.8, 1) - a.db (0.8, 1))); double jump = 0, was = 0; for (size_t i = 1; i < a.l.size(); ++i) { was = std::max (was, (double) std::abs (a.l[i] - a.l[i - 1])); jump = std::max (jump, (double) std::abs (c.l[i] - c.l[i - 1])); } check (jump < was * 1.5, "without a click"); }
    // out
    const auto wrong = [] (const Rig& r, bool over) { std::array<std::array<int, 128>, 17> n {}; int bad = 0; for (const auto& m : r.sent) { if (! m.isNoteOnOrOff()) { ++bad; continue; } auto& x = n[(size_t) m.getChannel()][(size_t) m.getNoteNumber()]; if (m.isNoteOn()) { bad += x != 0; x = 1; } else { bad += x != 1; x = 0; } } if (over) for (auto& c : n) for (int x : c) bad += x; return bad; };
    const auto ons = [] (const Rig& r) { std::vector<int> v; for (const auto& m : r.sent) if (m.isNoteOn()) v.push_back (m.getNoteNumber()); std::sort (v.begin(), v.end()); return v; };
    { Rig r; for (int s = 0; s < kSingers; ++s) r.proc.dial (singerParam (s, SRole))->put (TheNote); r.run (1, { on (57), on (60), on (64) }); check (ons (r) == std::vector<int> { 57, 60, 64 }, "a chord goes out as it is sung"); if (! r.sent.empty()) check (r.sent[0].getTimeStamp() < 0.03, say ("%.1f ms after the keys", r.sent[0].getTimeStamp() * 1000)); r.run (1, { off (57), off (60), off (64) }); check (wrong (r, true) == 0, "and stops with it"); }
    { Rig r; r.proc.dial (MidiOut)->put (ChannelEach); r.run (1, { on (57), on (60), on (64) }); std::set<int> ch; for (const auto& m : r.sent) ch.insert (m.getChannel()); r.run (0.5, { off (57), off (60), off (64) }); check (ch.size() == 8 && *ch.rbegin() == 8 && wrong (r, true) == 0, "a channel each"); }
    { Rig r; r.proc.setCurrentProgram (presetNamed ("Vocal Chops")); r.run (4, { on (57), on (60), on (64) }); const auto many = ons (r).size(); r.run (1, { off (57), off (60), off (64) }); check (many > 20 && wrong (r, true) == 0, say ("the chant goes out in its rhythm (%.0f notes)", (double) many)); }
    { Rig r; r.proc.dial (MidiOut)->put (0); r.run (1, { on (57), drum (16, 36) }); check (r.sent.empty(), "Nothing means nothing"); r.proc.dial (MidiOut)->put (1); r.run (0.2); const auto a = r.sent.size(); r.proc.dial (MidiOut)->put (0); r.run (0.2); check (a > 0 && wrong (r, true) == 0, "switching it off leaves nothing hanging"); r.proc.dial (MidiOut)->put (2); r.proc.setCurrentProgram (9); r.proc.conjure(); check ((int) r.proc.value (MidiOut) == 2, "it stays with the song when the sound changes"); }
    { Rig r; Dice d; for (int i = 0; i < 900; ++i) { std::vector<juce::MidiMessage> in; for (int k = 0; k < 3; ++k) { const int n = 36 + (int) (d.even() * 48); if (d.even() < 0.5f) in.push_back (on (n, 0.1f + 0.9f * d.even())); else in.push_back (off (n)); } if (d.even() < 0.4f) in.push_back (drum (16, d.even() < 0.5f ? 36 : 38, d.even())); if (d.even() < 0.05f) in.push_back (juce::MidiMessage::controllerEvent (1, 64, d.even() < 0.5f ? 127 : 0)); if (i % 23 == 0) r.proc.setCurrentProgram ((int) (d.even() * (float) r.proc.getNumPrograms())); if (i % 17 == 0) r.proc.dial (Hands)->put ((float) (int) (d.even() * 3)); if (i % 31 == 0) r.proc.dial (MidiOut)->put ((float) (int) (d.even() * 3)); if (i % 13 == 0) r.proc.dial (Drums)->put ((float) (int) (d.even() * 4)); if (i % 57 == 0) r.proc.dial (Ahead)->put (d.even() < 0.5f ? 0.f : 1.f); if (i % 201 == 200) r.proc.prepareToPlay (sr, 256); r.run (0.02, in); }
      const auto many = r.sent.size(); r.proc.panicRequest = true; r.run (1); check (r.finite && r.peak < 1 && wrong (r, true) == 0, say ("nine hundred random moments: %.0f messages, no note left hanging or started twice", (double) many)); }
    // seen
    { Rig r; Window w (r); w.go (0.5); Frame a, b, c; w.ed->choir().take (a); r.run (0.01, { drum (16, 36, 1.f) }); w.go (0.07); w.ed->choir().take (b); w.go (0.8); r.run (0.01, { drum (16, 38, 1.f) }); w.go (0.07); w.ed->choir().take (c); double nod = 0, turn = 0; for (size_t i = 0; i < 8; ++i) { nod += (a.singer[i].pitch - b.singer[i].pitch) / 8; turn += std::abs (c.singer[i].yaw - b.singer[i].yaw) / 8; } check (nod > 0.15 && turn > 0.08, say ("they nod to the kick (%.2f) and turn on the snare (%.2f)", nod, turn));
      Card k; if (k.ok) { w.ed->open (5); r.run (0.05, { on (45), on (57), on (60), on (64) }); w.go (1.2); w.shot (k, dir.getChildFile ("m1-before.png")); r.run (0.01, { drum (16, 36, 1.f) }); w.go (0.06); w.shot (k, dir.getChildFile ("m2-kick.png")); w.ed->setSize (1100, 720); w.go (0.6); w.shot (k, dir.getChildFile ("m3-small.png")); press (*w.ed, "?"); w.shot (k, dir.getChildFile ("m4-help.png")); } }
}
// a song of quarter notes: which syllable is sung on each of them? A quarter is eighty blocks
static constexpr double kEven = 140.625, kBeat = 80 * 256 / sr;
static std::vector<int> playFrom (Rig& r, double from, int beats, bool offGrid = false, int extraAt = -1, std::vector<juce::MidiMessage> extra = {})
{
    std::vector<int> v; r.head.bpm = kEven; r.head.playing = false; r.run (0.3); r.head.playing = true; r.head.ppq = from; if (offGrid) r.run (kBeat / 2); for (int b = 0; b < beats; ++b) { std::vector<juce::MidiMessage> in { on (57) }; if (b == extraAt) in.insert (in.end(), extra.begin(), extra.end()); r.run (kBeat * 0.6, in); v.push_back (r.proc.engine().wordNow.load() + 100 * r.proc.engine().verseNow.load()); r.run (kBeat * 0.4, { off (57) }); } r.head.playing = false; r.run (0.05); return v;
}
static juce::String list (const std::vector<int>& v) { juce::String s; for (int x : v) s << (s.isEmpty() ? "" : " ") << x; return s; }
static void sings (Rig& r, const std::vector<int>& got, const std::vector<int>& want, const juce::String& what) { juce::ignoreUnused (r); check (got == want, what + " (" + list (got) + (got == want ? "" : ", not " + list (want)) + ")"); }
static void eight (Rig& r) { r.proc.edit ([] (Patch& p) { p.v[Chant] = 0; p.v[WordsOn] = EveryKey; p.verse[0].text = "one two three four five six sev'n eight"; p.verse[1].text = "ah bee cee dee"; p.verse[0].english = p.verse[1].english = true; }); check (r.proc.syllables (0).size() == 8 && r.proc.syllables (1).size() == 4, "eight words and four letters"); }
static void song()
{
    // ---- following the song
    { Rig r; check (r.proc.value (Follow) > 0.5f, "a new Evensong follows the song"); eight (r); sings (r, playFrom (r, 0, 8), { 0, 1, 2, 3, 4, 5, 6, 7 }, "from the top"); sings (r, playFrom (r, 4, 4), { 4, 5, 6, 7 }, "started in the middle: the words that belong there"); sings (r, playFrom (r, 4.6, 3), { 5, 6, 7 }, "started between two notes, the next one is right"); sings (r, playFrom (r, 2, 2), { 2, 3 }, "a loop, first time"); sings (r, playFrom (r, 2, 2), { 2, 3 }, "and again"); sings (r, playFrom (r, 0, 3), { 0, 1, 2 }, "and from the top once more");
      // round a loop without a stop
      r.head.playing = true; r.head.ppq = 4; std::vector<int> v; for (int round = 0; round < 3; ++round) { r.head.ppq = 4; for (int b = 0; b < 3; ++b) { r.run (kBeat * 0.6, { on (57) }); v.push_back (r.proc.engine().wordNow.load()); r.run (kBeat * 0.4, { off (57) }); } } r.head.playing = false; sings (r, v, { 4, 5, 6, 4, 5, 6, 4, 5, 6 }, "going round and round");
      juce::MemoryBlock m; r.proc.getStateInformation (m); Rig b; b.proc.setStateInformation (m.getData(), (int) m.getSize()); sings (b, playFrom (b, 5, 3), { 5, 6, 7 }, "opened again, they still know the song"); b.proc.dial (Follow)->put (0); sings (b, playFrom (b, 5, 3), { 0, 1, 2 }, "Follow song off: every start is the first word, as before"); b.proc.dial (Follow)->put (1); b.proc.forgetPlaces(); sings (b, playFrom (b, 5, 2), { 0, 1 }, "forgotten: from the top");
      // a phrase that goes on for longer, a note taken away and one put in
      Rig c; eight (c); playFrom (c, 0, 8); sings (c, playFrom (c, 0, 2), { 0, 1 }, "played again from the start"); c.proc.edit ([] (Patch& p) { p.verse[0].text = "one two three four"; }); sings (c, playFrom (c, 4, 4), { 0, 1, 2, 3 }, "other words, shorter ones: counted round"); }
    // ---- a muted pattern, a hole, and a new part at the end
    { Rig r; eight (r); playFrom (r, 0, 7); const auto silent = [&] (double from, double beats) { r.head.bpm = kEven; r.head.playing = false; r.run (0.3); r.head.playing = true; r.head.ppq = from; r.run (beats * kBeat); }; const auto on2 = [&] (int beats) { std::vector<int> v; for (int b = 0; b < beats; ++b) { r.run (kBeat * 0.6, { on (57) }); v.push_back (r.proc.engine().wordNow.load()); r.run (kBeat * 0.4, { off (57) }); } r.head.playing = false; r.run (0.05); return v; };
      silent (0, 5); sings (r, on2 (2), { 5, 6 }, "a muted part, and then the right words again"); check (r.proc.places (0).size() == 7, "and what was muted isn't forgotten"); sings (r, playFrom (r, 7, 2), { 7, 0 }, "started after everything they know: on from there"); r.proc.dial (Restart)->put (2); sings (r, playFrom (r, 0, 3), { 1, 2, 3 }, "Words start over: Never still means never"); r.proc.dial (Restart)->put (0); r.proc.forgetPlaces(); sings (r, playFrom (r, 0, 7), { 0, 1, 2, 3, 4, 5, 6 }, "from the top"); silent (1, 1); sings (r, on2 (4), { 1, 2, 3, 4 }, "one note deleted: the words move up"); sings (r, playFrom (r, 4, 2), { 3, 4 }, "and later too"); }
    { Rig r; eight (r); playFrom (r, 0, 8, false, 3, { on (13) }); r.head.playing = false; r.run (0.3); r.head.playing = true; r.head.ppq = 0; r.run (6 * kBeat); r.run (kBeat * 0.6, { on (57) }); check (r.proc.engine().verseNow.load() == 1 && r.proc.engine().wordNow.load() == 3, "a muted part with another verse in it: verse and word are right again"); r.head.playing = false; }
    // ---- slurs: legato keys stay on the vowel, and it still fits
    { Rig r; eight (r); r.proc.dial (WordsOn)->put (AfterBreath); const auto pass = [&] (double from) { std::vector<int> v; r.head.bpm = kEven; r.head.playing = false; r.run (0.4); r.head.playing = true; r.head.ppq = from; for (int b = (int) from; b < 8; ++b) { const bool tied = b % 2 == 1; std::vector<juce::MidiMessage> in { on (57 + b) }; r.run (kBeat * 0.5, in); if (tied) r.run (kBeat * 0.1, { off (57 + b - 1) }); else r.run (kBeat * 0.1); v.push_back (r.proc.engine().wordNow.load()); if (tied) r.run (kBeat * 0.4, { off (57 + b) }); else r.run (kBeat * 0.4); } r.head.playing = false; r.run (0.1); return v; }; sings (r, pass (0), { 0, 0, 1, 1, 2, 2, 3, 3 }, "tied notes keep the vowel"); sings (r, pass (4), { 2, 2, 3, 3 }, "and from the middle too"); }
    // ---- verses by key, on the very same moment as a note
    { Rig r; eight (r); sings (r, playFrom (r, 0, 6, false, 3, { on (13) }), { 0, 1, 2, 100, 101, 102 }, "a verse key together with a note: that note is the first of the new verse"); sings (r, playFrom (r, 4, 2), { 101, 102 }, "started in the middle, the verse is right as well"); sings (r, playFrom (r, 1, 4, false, 2, { on (13) }), { 1, 2, 100, 101 }, "and back before it"); }
    // ---- marks
    { Rig r; eight (r); r.proc.dial (Follow)->put (0); r.proc.edit ([] (Patch& p) { p.marks = { { 4, 0, 6 }, { 6, 1, 1 } }; }); sings (r, playFrom (r, 0, 8), { 0, 1, 2, 3, 6, 7, 101, 102 }, "marks: from bar 2 and from its third beat"); r.proc.dial (Follow)->put (1); playFrom (r, 0, 8); sings (r, playFrom (r, 5, 3), { 7, 101, 102 }, "started between marks"); juce::MemoryBlock m; r.proc.getStateInformation (m); Rig b; b.proc.setStateInformation (m.getData(), (int) m.getSize()); check (b.proc.marked() == r.proc.marked() && ! b.proc.marked().empty(), "marks are saved"); r.proc.edit ([] (Patch& p) { p.marks.clear(); }); sings (r, playFrom (r, 0, 4), { 0, 1, 2, 3 }, "taken away, it goes on counting"); check (r.proc.undo() && r.proc.marked().size() == 2, "undo puts them back"); }
    { bool ok = true; for (const auto& [t, want] : std::initializer_list<std::pair<const char*, double>> { { "17", 64 }, { "17.3", 66 }, { "bar 2", 4 }, { "17:09:00", 66 }, { "1", 0 }, { "0", -1 }, { "x", -1 }, { "3.9", -1 }, { "", -1 }, { "2.3.5", 6.5 } }) { const double got = evui::WordsPanel::barAt (t, 4); if (std::abs (got - want) > 1e-9) { ok = false; std::printf ("      %s gives %.2f, not %.2f\n", t, got, want); } } check (ok && evui::WordsPanel::barName (66, 4) == "17.3" && evui::WordsPanel::barName (64, 4) == "17", "bars can be typed the usual ways"); }
    // ---- a word said another way
    { EvensongProcessor::wordBook().deleteFile(); Rig r; r.proc.edit ([] (Patch& p) { p.verse[0].text = "Solberg sings, solberg's day"; p.verse[0].english = true; }); const auto was = r.proc.syllables (0).size(); r.proc.teach ("Solberg", "nee-gawr", true); const auto& s = r.proc.syllables (0); check (s.size() >= 4 && spell (s[0]) == spell (read ("nee", true)[0]) && spell (s[1]) == spell (read ("gawr", true)[0]), say ("said the new way (%.0f syllables, were %.0f)", (double) s.size(), (double) was)); check (juce::String::fromUTF8 (s[0].shown) + juce::String::fromUTF8 (s[1].shown) == "Solberg", "and written the old way: " + juce::String (s[0].shown) + "-" + s[1].shown);
      juce::MemoryBlock m; r.proc.getStateInformation (m); Rig b; b.proc.edit ([] (Patch& p) { p.verse[0].text = "Hey Solberg"; p.verse[0].english = true; }); check (b.proc.own().size() == 1 && spell (b.proc.syllables (0)[1]) == spell (s[0]), "remembered in a new project"); EvensongProcessor::wordBook().deleteFile(); Rig c; c.proc.setStateInformation (m.getData(), (int) m.getSize()); check (c.proc.own() == r.proc.own(), "and the project knows it by itself"); r.proc.teach ("solberg", "", true); check (r.proc.own().empty() && r.proc.syllables (0).size() == was, "the ordinary way again"); check (r.proc.undo() && r.proc.own().size() == 1, "undo"); Rig d; d.proc.edit ([] (Patch& p) { p.verse[0].text = "Hey Solberg"; }); check (d.proc.own().empty(), "forgotten in new projects");
      for (const char* t : { "", "-", "[", "]", "a-", "-a", "solberg-", "- solberg -", "[s] solberg [t", "solberg, solberg. -- solberg", "h\xc3\xa5kon solberg" }) { std::vector<Token> k; const auto v = readWords (t, true, { { "solberg", "nee-gawr", true } }, &k); int most = 0; for (const auto& x : k) most = std::max (most, x.first + x.count); check (most <= (int) v.size(), juce::String ("odd text is safe: ") + juce::String::fromUTF8 (t)); } }
    // ---- hearing one word
    { Rig r; eight (r); r.run (0.5, { on (57) }); r.run (1.5, { off (57) }); r.clear(); r.proc.hear (4, 1); r.run (0.5); const int w = r.proc.engine().wordNow.load(); const double loud = r.db (0.1, 0.4); r.run (3); check (w == 4 && loud > -45 && r.db (3, 3.4) < -60, say ("one word by itself (%.0f dB, then %.0f)", loud, r.db (3, 3.4))); r.run (0.3, { on (57) }); check (r.proc.engine().wordNow.load() == 1, "and the next key goes on where you were"); r.run (0.3, { off (57) }); r.proc.hear (0, 8); r.run (0.1); r.proc.panicRequest = true; r.run (6); check (r.proc.engine().throatsNow.load() == 0, "nothing hangs"); }
    // ---- words that stay
    { Rig r; eight (r); r.proc.keep (true); const auto t = r.proc.words (0).text; r.proc.setCurrentProgram (9); const auto lane = r.proc.words (0).lane; check (r.proc.words (0).text == t && lane == presetPatch (9).verse[0].lane, "Keep words: another sound, the same words, its own rhythm"); r.proc.conjure(); check (r.proc.words (0).text == t, "Conjure too"); juce::MemoryBlock m; r.proc.getStateInformation (m); Rig b; b.proc.setStateInformation (m.getData(), (int) m.getSize()); check (b.proc.keepWords && b.proc.words (0).text == t, "it is saved"); r.proc.keep (false); r.proc.setCurrentProgram (10); check (r.proc.words (0).text == presetPatch (10).verse[0].text, "off: the sound brings its own"); }
    // ---- a sound of your own, opened from the list: what belongs to the song stays
    { Rig a; a.proc.setCurrentProgram (3); a.proc.dial (MidiOut)->put (2); a.proc.edit ([] (Patch& p) { p.marks = { { 8, 0, 1 } }; }); juce::MemoryBlock m; a.proc.getStateInformation (m); Rig r; eight (r); playFrom (r, 0, 8); r.proc.edit ([] (Patch& p) { p.marks = { { 40, 0, 2 } }; }); r.proc.soundOnly = true; r.proc.setStateInformation (m.getData(), (int) m.getSize()); r.proc.soundOnly = false; check (r.proc.words (0).text == a.proc.words (0).text && std::abs (r.proc.value (Effort) - a.proc.value (Effort)) < 1e-3 && r.proc.marked().size() == 1 && r.proc.marked()[0].beat == 40 && (int) r.proc.value (MidiOut) == 1 && r.proc.places (0).size() == 8, "a sound of yours brings its sound and words, not its song"); }
    // ---- solo and mute
    { const auto take = [] (std::vector<int> mute, std::vector<int> solo, int only = -1) { Rig r; r.proc.edit ([&] (Patch& p) { p.v[Space] = 0; p.v[Squash] = 0; for (int s = 0; s < kSingers; ++s) { p.v[(size_t) singerParam (s, SRole)] = TheNote; if (only >= 0) p.v[(size_t) singerParam (s, SLevel)] = s == only ? 0.f : -60.f; } for (int s : mute) p.v[(size_t) (Mute0 + s)] = 1; for (int s : solo) p.v[(size_t) (Solo0 + s)] = 1; }); r.run (1.5, { on (57) }); return r; };
      auto full = take ({}, {}), none = take ({ 0, 1, 2, 3, 4, 5, 6, 7 }, {}), one = take ({}, { 2 }), both = take ({ 2 }, { 2 }); check (none.db (0.5, 1.5) < -80, say ("everybody muted: %.0f dB", none.db (0.5, 1.5))); check (one.db (0.5, 1.5) < full.db (0.5, 1.5) - 4 && one.db (0.5, 1.5) > full.db (0.5, 1.5) - 16, say ("one of eight: %.1f dB below everybody", full.db (0.5, 1.5) - one.db (0.5, 1.5))); check (std::abs (both.db (0.5, 1.5) - one.db (0.5, 1.5)) < 0.01, "solo beats mute"); check (one.proc.heard (2) && ! one.proc.heard (3), "and the window knows who is heard");
      Rig r = take ({}, {}); r.clear(); for (int s = 0; s < kSingers; ++s) r.proc.dial (Mute0 + s)->put (1); r.run (0.3); double jump = 0, was = 0; for (size_t i = 1; i < r.l.size(); ++i) jump = std::max (jump, (double) std::abs (r.l[i] - r.l[i - 1])); for (size_t i = 1; i < full.l.size(); ++i) was = std::max (was, (double) std::abs (full.l[i] - full.l[i - 1])); check (r.db (0.08, 0.3) < -70 && jump < was * 1.2, say ("in the middle of a note: %.0f dB after 80 ms, no click", r.db (0.08, 0.3))); for (int s = 0; s < kSingers; ++s) r.proc.dial (Mute0 + s)->put (0); r.clear(); r.run (0.3); check (r.db (0.1, 0.3) > full.db (0.5, 1.5) - 4, "and back in the same note"); r.proc.dial (Mute0 + 1)->put (1); r.proc.setCurrentProgram (4); check (r.proc.value (Mute0 + 1) < 0.5f, "another sound starts with nobody muted"); }
}
static void take()
{
    { Rig r; const auto s = r.proc.lastSung(); check (! s.events.empty() && s.beats >= 4, say ("nothing played yet: the sound's own phrase, %.0f beats", s.beats)); }
    // eight notes in a song, two bars from bar 3 on
    Rig r; eight (r); r.proc.edit ([] (Patch& p) { p.v[Ahead] = 0; }); playFrom (r, 8, 8); r.run (2); const auto s = r.proc.lastSung(); check (s.running && std::abs (s.beat - 8) < 1e-6 && std::abs (s.beats - 8) < 1e-6 && std::abs (s.bpm - kEven) < 1e-3, say ("two bars, from beat %.1f, %.1f long", s.beat, s.beats));
    std::vector<Sung> n; const double t0 = juce::Time::getMillisecondCounterHiRes(); auto whole = record (s, WithItsRoom, nullptr, &n); const double ms = juce::Time::getMillisecondCounterHiRes() - t0; check (whole.size() == 1 && ! whole[0].empty(), say ("sung once more in %.0f ms, %.1f s long", ms, (double) whole[0].l.size() / s.rate)); if (whole.empty()) return; std::vector<double> starts; for (const auto& x : n) if (starts.empty() || x.beat > starts.back() + 0.3) starts.push_back (x.beat); double off2 = 0; for (size_t i = 0; i < starts.size(); ++i) off2 = std::max (off2, std::abs (starts[i] - (double) i)); check (starts.size() == 8 && off2 < 0.08, say ("%.0f notes, at most %.3f beats beside theirs", (double) starts.size(), off2));
    Rig live; eight (live); live.head.bpm = kEven; live.run (0.3); live.clear(); live.head.playing = true; live.head.ppq = 8; for (int b = 0; b < 8; ++b) { live.run (kBeat * 0.6, { on (57) }); live.run (kBeat * 0.4, { off (57) }); } const auto level = [&] (const std::vector<float>& x, double rate, double a, double b) { double q = 0; const auto i0 = (size_t) (a * rate), i1 = std::min (x.size(), (size_t) (b * rate)); for (size_t i = i0; i < i1; ++i) q += x[i] * (double) x[i]; return 10 * std::log10 (q / (double) std::max<size_t> (1, i1 - i0) + 1e-12); }; double worst = 0, both = 0; std::printf ("     "); for (int b = 0; b < 8; ++b) { const double a = level (live.l, sr, b * kBeat, (b + 1) * kBeat), c = level (whole[0].l, s.rate, b * kBeat, (b + 1) * kBeat); std::printf (" %.1f/%.1f", a, c); worst = std::max (worst, std::abs (a - c)); both += (a - c) / 8; } std::printf (" dB, live and taken\n"); check (std::abs (both) < 1.5 && worst < 7, say ("as loud as it was: %.1f dB on average, %.1f dB on the furthest note", both, worst));       // nobody sings a line twice alike: between two takes the furthest note is 4 dB off as a rule, and 6 dB now and then
    const auto loop = record (s, AsLoop); check (loop.size() == 1 && loop[0].l.size() == (size_t) std::llround (s.beats * 60 / s.bpm * s.rate), "a loop is exactly its bars"); double seam = std::abs (loop[0].l.back() - loop[0].l.front()), most = 0; for (size_t i = 1; i < loop[0].l.size(); ++i) most = std::max (most, (double) std::abs (loop[0].l[i] - loop[0].l[i - 1])); check (seam <= most, say ("no click where it comes round (%.4f, elsewhere up to %.4f)", seam, most));
    { auto q = s; q.patch.v[Squash] = q.patch.v[Grit] = 0; q.patch.v[(size_t) (Mute0 + 3)] = 1; const double t1 = juce::Time::getMillisecondCounterHiRes(); const auto each = record (q, EachAlone); const double ms1 = juce::Time::getMillisecondCounterHiRes() - t1; const auto all8 = record (q, WithItsRoom); check (each.size() == 7, say ("everybody by themselves: %.0f files in %.0f ms, the muted one left out", (double) each.size(), ms1)); std::vector<float> sum (all8[0].l.size(), 0.f); for (const auto& t : each) for (size_t i = 0; i < std::min (sum.size(), t.l.size()); ++i) sum[i] += t.l[i]; const double a = level (sum, s.rate, 0, 3), b = level (all8[0].l, s.rate, 0, 3); check (std::abs (a - b) < 1.5, say ("together they are the choir again (%.1f and %.1f dB)", a, b)); }
    { ev::Halt stop { true }; check (record (s, WithItsRoom, &stop).empty(), "it can be told to stop"); }
    // the chant, sing ahead, and holding a key down for good
    { Rig c; c.proc.setCurrentProgram (presetNamed ("Vocal Chops")); c.proc.dial (Ahead)->put (1); c.head.bpm = 120; c.head.playing = true; c.head.ppq = 4; c.run (4, { on (57), on (60), on (64) }); const auto q = c.proc.lastSung(); std::vector<Sung> k; const auto t = record (q, AsLoop, nullptr, &k); check (t.size() == 1 && q.beats == 8 && k.size() > 20, say ("a chant that is still going: %.0f beats, %.0f notes", q.beats, (double) k.size())); }
    { Rig c; c.head.bpm = 100; c.proc.phrase = Tune; c.proc.playOn = true; c.run (3); const auto q = c.proc.lastSung(); check (q.beats == phraseBeats (Tune), "after Play: the whole phrase it plays, once"); }
    // the files
    const auto made = EvensongProcessor::write (loop, s, AsLoop, "Evensong"); check (made.size() == 1 && juce::File (made[0]).isAChildOf (EvensongProcessor::elsewhere), "written down as " + (made.isEmpty() ? juce::String() : juce::File (made[0]).getFileName())); if (! made.isEmpty()) { juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (juce::File (made[0]).createInputStream().release(), true)); check (rd != nullptr && rd->lengthInSamples == (juce::int64) loop[0].l.size() && rd->bitsPerSample == 24 && rd->metadataValues[juce::WavAudioFormat::acidBeats] == "8", "a 24-bit file that knows its tempo"); }
    // the handles, with a mouse
    { Window w (r); auto& a = *all<evui::AudioDrag> (*w.ed)[0]; a.mouseEnter (w.m.make (a, { 5, 5 }, { 5, 5 })); const auto f = a.files(); check (f.size() == 1 && juce::File (f[0]).existsAsFile() && a.files() == f, "the audio handle: one file, and the same one when nothing changed"); a.choose (EachAlone); check (a.files().size() == 8, "eight singers, eight files"); auto& d = *all<evui::NoteDrag> (*w.ed)[0]; const auto [notes, beats] = d.make(); check (notes.size() >= 8 && beats == 8, say ("the MIDI handle: %.0f notes in %.0f beats", (double) notes.size(), beats)); }
}
static void demos (const juce::File& dir)
{
    std::vector<float> l, q; for (const char* name : { "Evensong", "Vocal Chops", "Monks", "Modern Lead", "Talking Bass", "Village Women", "Gate to Heaven", "Glass Angels" }) { Rig r; r.proc.setCurrentProgram (presetNamed (name)); r.proc.phrase = Fits; r.head.bpm = 112; r.proc.playOn = true; r.run (8.57); r.proc.playOn = false; r.run (1.8); l.insert (l.end(), r.l.begin(), r.l.end()); q.insert (q.end(), r.r.begin(), r.r.end()); } writeWav (dir.getChildFile ("Evensong.wav"), l, q); check (true, "Evensong.wav");
}

// plays a score to a file, for the samples on the page. A line each: sound <name>, plain (every knob as it was made), bpm 109, text <words>, latin <words>, knob <id> <value>, only <body> (one singer, that big),
// phrase <beats> (what Play plays), at <beat> <key> <beats> [<how hard>], ring <seconds>
static void score (const juce::File& wav, const juce::File& from)
{
    Rig r; double end = 0, ring = 3; bool plays = false; struct Turn { double at; juce::MidiMessage m; }; std::vector<Turn> turns; juce::StringArray lines; from.readLines (lines); check (lines.size() > 1, "a score: " + from.getFileName());
    for (const auto& line : lines)
    {
        const auto what = line.upToFirstOccurrenceOf (" ", false, false), rest = line.fromFirstOccurrenceOf (" ", false, false).trim(); const auto w = juce::StringArray::fromTokens (rest, " ", ""); if (what.isEmpty() || what.startsWith ("#")) continue;
        if (what == "sound") { r.proc.setCurrentProgram (presetNamed (rest.toRawUTF8())); r.proc.phrase = Fits; } else if (what == "plain") r.proc.edit ([] (Patch& p) { p.v = plainValues(); }); else if (what == "bpm") r.head.bpm = rest.getDoubleValue(); else if (what == "ring") ring = rest.getDoubleValue();
        else if (what == "text" || what == "latin") r.proc.edit ([&] (Patch& p) { p.verse[0].text = rest.toStdString(); p.verse[0].english = what == "text"; });
        else if (what == "knob") { int k = 0; while (k < kParams && w[0] != defs()[(size_t) k].id) ++k; check (k < kParams, "knob " + rest); if (k < kParams) r.proc.dial (k)->put (w[1].getFloatValue()); }
        else if (what == "only") r.proc.edit ([&] (Patch& p) { for (int s = 1; s < kSingers; ++s) p.v[(size_t) singerParam (s, SOn)] = 0; p.v[(size_t) singerParam (0, SBody)] = rest.getFloatValue(); p.v[(size_t) singerParam (0, SPan)] = p.v[(size_t) singerParam (0, SFar)] = p.v[(size_t) singerParam (0, STone)] = 0; });
        else if (what == "phrase") { plays = true; end = rest.getDoubleValue(); }
        else if (what == "at") { const double a = w[0].getDoubleValue(), b = a + w[2].getDoubleValue(); const int key = w[1].getIntValue(); turns.push_back ({ a, on (key, w.size() > 3 ? w[3].getFloatValue() : 0.72f) }); turns.push_back ({ b, off (key) }); end = std::max (end, b); }
        else check (false, "what is this? " + line);
    }
    // the same key again: let go of it first
    std::stable_sort (turns.begin(), turns.end(), [] (const Turn& a, const Turn& b) { return std::abs (a.at - b.at) > 1e-6 ? a.at < b.at : a.m.isNoteOff() && ! b.m.isNoteOff(); }); pump (60); const double beat = 60 / r.head.bpm, late = r.proc.value (Ahead) > 0.5f ? Engine::kAhead : 0; r.run (0.1); r.clear(); r.proc.playOn = plays;
    const auto until = [&] (double t) { if (const double s = t - (double) r.l.size() / sr; s > 0.5 * 256 / sr) r.run (s - 0.999 * 256 / sr + 0.5 * 256 / sr); };
    for (size_t i = 0; i < turns.size();) { until (turns[i].at * beat); std::vector<juce::MidiMessage> now; for (const double t = turns[i].at; i < turns.size() && std::abs (turns[i].at - t) < 1e-6; ++i) now.push_back (turns[i].m); r.run (256 / sr * 0.5, now); }
    until (end * beat); r.proc.playOn = false; r.run (ring + late); check (r.finite && r.peak > 0.02 && r.peak <= 1, say ("%.1f s, peak %.2f", (double) r.l.size() / sr, r.peak)); wav.getParentDirectory().createDirectory(); writeWav (wav, r.l, r.r);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::String part = argc > 1 ? argv[1] : "playing"; const juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "."); dir.createDirectory(); EvensongProcessor::elsewhere = dir.getChildFile ("elsewhere"); EvensongProcessor::elsewhere.createDirectory(); EvensongProcessor::wordBook().deleteFile();      // nothing here writes into your folders
    const auto file = [&] (int i) { return juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[i])); }; if (part == "score" && argc > 4) score (file (3), file (4));
    if (part == "playing") playing(); if (part == "saving") saving(); if (part == "song") song(); if (part == "take") take(); if (part == "window") window(); if (part == "pictures") pictures (dir); if (part == "faces") faces (dir); if (part == "screen") screen (dir); if (part == "demos") demos (dir); if (part == "without") without (dir); if (part == "carol") carol (dir); if (part == "midi") midi (dir); std::printf (fails == 0 ? "All good\n" : "%d failed\n", fails); return fails == 0 ? 0 : 1;
}
