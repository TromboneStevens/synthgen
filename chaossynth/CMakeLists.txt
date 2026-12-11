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
# Auto-install destination
#
# COPY_PLUGIN_AFTER_BUILD copies the built plugin into a VST3 folder after each
# build. We copy to the standard system folder,
# C:\Program Files\Common Files\VST3, because FL Studio scans it reliably by
# default. That folder needs Administrator rights to write, so run the build
# from an *Administrator* terminal (see BUILDING_WINDOWS.md) and the copy
# succeeds with no prompt. A normal (non-admin) build still compiles fine; only
# the final copy step would fail, and the .vst3 is still produced under build\.
#
# Override the destination if you want a different folder, e.g.:
#   cmake -B build -DCHAOS_VST3_DEST="D:/MyVstPath" ...
#
# On macOS/Linux the JUCE defaults are per-user already, so leave them alone.
# ---------------------------------------------------------------------------
set(CHAOS_VST3_COPY_DIR "")
if(WIN32)
    if(DEFINED CHAOS_VST3_DEST)
        file(TO_CMAKE_PATH "${CHAOS_VST3_DEST}" _chaos_vst3_dest)
    else()
        file(TO_CMAKE_PATH "$ENV{CommonProgramFiles}/VST3" _chaos_vst3_dest)
    endif()
    set(CHAOS_VST3_COPY_DIR "VST3_COPY_DIR;${_chaos_vst3_dest}")
    message(STATUS "ChaosSynth: VST3 will auto-install to ${_chaos_vst3_dest}")
    message(STATUS "ChaosSynth: run the build from an Administrator terminal so the copy to Program Files succeeds")
endif()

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
    COPY_PLUGIN_AFTER_BUILD TRUE            # auto-install the built plugin
    ${CHAOS_VST3_COPY_DIR}                  # per-user dest on Windows (see below)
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
