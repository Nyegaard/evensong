// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Panels.h"
#include "MidiLamps.h"
#include "UserPresets.h"
#include <juce_opengl/juce_opengl.h>

class EvensongEditor : public juce::AudioProcessorEditor, private juce::OpenGLRenderer, private juce::Timer
{
public:
    explicit EvensongEditor (EvensongProcessor&);
    ~EvensongEditor() override;
    void paint (juce::Graphics&) override; void resized() override;
    void step (double seconds);                      // one picture further, for the offline test. In a host the screen sets the pace
    evui::Stage& choir() { return stage; } juce::Rectangle<int> stageArea() const { return stage.getBounds(); } const juce::String& saying() const { return info; } void open (int page); evui::Slip& card() { return slip; } void step1 (int by);
    static inline bool remembers = true, draws = true, noCard = false;       // the size of the window; the stage, by itself. Off in the offline test. noCard: as if the graphics card were too old
    std::atomic<int> pictures { 0 };

private:
    void newOpenGLContextCreated() override; void renderOpenGL() override; void openGLContextClosing() override;
    void timerCallback() override; void frame(); void say (const juce::String& s) { news = s; newsUntil = juce::Time::getMillisecondCounter() + 7000; } juce::String pointedAt(); void sync();
    void showTrouble (const juce::String&);

    EvensongProcessor& proc; evui::Look look; evui::Stage stage; evui::WordsPanel words; evui::MouthPad mouth; evui::VoicePage voice; evui::Tabs tabs; evui::ChoirPage choirPage; evui::ChantPage chant; evui::MoverPage movers; evui::SoundPage sound; evui::SingerPage singers; evui::MidiPage midi; fam::MidiLamps lamps; evui::HelpOverlay help; evui::Slip slip; evui::Encore encore; evui::AudioDrag audio; evui::NoteDrag notes; std::array<evui::Page*, 6> pages {}; int page = 0;
    fam::PresetBox presetBox; std::unique_ptr<fam::PresetMenu> presets; juce::TextButton prevBtn { "<" }, nextBtn { ">" }, conjureBtn { "Conjure" }, undoBtn { "Undo" }, redoBtn { "Redo" }, playBtn { "Play" }, helpBtn { "?" }; juce::ComboBox phraseBox;
    juce::MidiKeyboardComponent keyboard; juce::String info, news; juce::uint32 newsUntil = 0; juce::Rectangle<int> infoArea, logoArea, tabArea; int age = 0;
    juce::PropertiesFile settings; bool ready = false;
    // the drawing side
    juce::OpenGLContext gl; ev::Renderer renderer; ev::Frame drawn; bool haveFrame = false; std::atomic<int> sx { 0 }, sy { 0 }, sw { 0 }, sh { 0 }, whole { 0 }; std::atomic<bool> works { false }, hopeless { false }; std::mutex troubleLock; juce::String trouble; juce::Label troubleText; double lastFrame = 0; std::unique_ptr<juce::VBlankAttachment> vblank;
};
