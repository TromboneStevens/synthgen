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
# COPY_PLUGIN_AFTER_BUILD copies the built plugin into the system VST3 folder
# after each build. On Windows that default is C:\Program Files\Common
# Files\VST3, which needs Administrator rights and makes a normal build fail
# with "Permission denied". Instead we point the VST3 copy at a per-user folder
# that never needs admin. Add this same folder to FL Studio's plugin search
# paths (see BUILDING_WINDOWS.md).
#
# On macOS/Linux the JUCE defaults are per-user already, so leave them alone.
# ---------------------------------------------------------------------------
set(CHAOS_VST3_COPY_DIR "")
if(WIN32)
    # $ENV{LOCALAPPDATA} = C:\Users\<you>\AppData\Local
    file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}/Programs/Common/VST3" _chaos_user_vst3)
    set(CHAOS_VST3_COPY_DIR "VST3_COPY_DIR;${_chaos_user_vst3}")
    message(STATUS "ChaosSynth: VST3 will auto-install to ${_chaos_user_vst3}")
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
