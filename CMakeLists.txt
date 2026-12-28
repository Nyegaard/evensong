# SPDX-License-Identifier: AGPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
# on a Mac: for Apple's own processors and Intel ones in the same file, from macOS 11 on. Nobody else looks at these two
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(Evensong VERSION 0.1.0)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")      # everything it needs is inside: nothing else to install
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# AU is Apple-only (Logic Pro needs it); VST3 everywhere else
if(APPLE)
    set(PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(PLUGIN_FORMATS VST3 Standalone)
endif()

set(ENGINE Source/Phones.cpp Source/Glottis.cpp Source/Engine.cpp Source/Script.cpp Source/Presets.cpp Source/Record.cpp)
set(WINDOW Source/Ui.cpp Source/Panels.cpp Source/Render.cpp)

if(MSVC)
    set_source_files_properties(${ENGINE} PROPERTIES COMPILE_OPTIONS "/O2;/fp:precise")
endif()

# the maker's name and the two codes are how a song finds its plugin again: leave them as they are
juce_add_plugin(Evensong
    COMPANY_NAME "Portamancer"
    PRODUCT_NAME "Evensong"
    PLUGIN_MANUFACTURER_CODE Pmnc
    PLUGIN_CODE Evsg
    FORMATS ${PLUGIN_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

target_sources(Evensong PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp ${ENGINE} ${WINDOW})

target_compile_definitions(Evensong PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Evensong
    PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_opengl
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Offline check of the engine. RenderTest <part ...> runs some of it
add_executable(RenderTest Tools/RenderTest.cpp ${ENGINE})

# Offline check of the real plugin: a pretend host and mouse, saving, undo, levels, and pictures of the window
juce_add_console_app(ShotTest PRODUCT_NAME "ShotTest")
target_sources(ShotTest PRIVATE Tools/ShotTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp ${ENGINE} ${WINDOW})
target_compile_definitions(ShotTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Evensong" JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ShotTest
    PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_opengl
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The finished plugin file, loaded the way a music program does it
juce_add_console_app(HostTest PRODUCT_NAME "HostTest")
target_sources(HostTest PRIVATE Tools/HostTest.cpp ${ENGINE})
target_compile_definitions(HostTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(HostTest PRIVATE juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags)
