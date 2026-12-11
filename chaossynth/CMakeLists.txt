cmake_minimum_required(VERSION 3.22)

project(ChaosSynth VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE
#
# Pulled automatically at configure time via FetchContent so there is nothing
# to install by hand. Pinned to a known-good stable tag. The first configure
# downloads JUCE (a few minutes); later builds are cached.
# ---------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# The plugin target
# ---------------------------------------------------------------------------
juce_add_plugin(ChaosSynth
    COMPANY_NAME            "TromboneStevens"
    PLUGIN_MANUFACTURER_CODE Tstv          # 4 chars, one uppercase
    PLUGIN_CODE             Csy1           # 4 chars, unique per plugin
    FORMATS                 VST3 Standalone
    PRODUCT_NAME            "ChaosSynth"
    IS_SYNTH                TRUE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE           # set TRUE locally to auto-install
)

juce_generate_juce_header(ChaosSynth)

target_sources(ChaosSynth PRIVATE
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    source/SynthVoice.cpp
    source/Randomizer.cpp
)

target_compile_definitions(ChaosSynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0           # allowed under GPLv3
)

target_link_libraries(ChaosSynth PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PRIVATE
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
