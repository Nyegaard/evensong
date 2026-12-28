// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The picture of the choir: masks in hoods, drawn by the graphics card, straight from what the engine says their mouths are doing
#include <juce_opengl/juce_opengl.h>
#include <array>

namespace ev
{
struct Frame
{
    struct One { float x = 0, y = 0, size = 0.4f, far = 0, jaw = 0, wide = 0.5f, level = 0, eyes = 0, yaw = 0, pitch = 0, seed = 0, hot = 0, r = 1, g = 1, b = 1, hiss = 0; };
    std::array<One, 8> singer; int count = 0, place = 3; float time = 0, loud = 0;       // the nearest one first
    struct Pane { float r = 1, g = 1, b = 1, level = 0; }; std::array<Pane, 8> pane;      // the eight windows behind them
};
class Renderer
{
public:
    bool start (juce::OpenGLContext&); void stop();
    void draw (const Frame&, juce::Rectangle<int> area, bool fresh);
    const juce::String& trouble() const { return wrong; }
private:
    void quad (juce::OpenGLShaderProgram&);
    juce::OpenGLContext* gl = nullptr; std::unique_ptr<juce::OpenGLShaderProgram> scene, copy; juce::OpenGLFrameBuffer small; unsigned array = 0, corners = 0; juce::String wrong;
};
} // namespace ev
