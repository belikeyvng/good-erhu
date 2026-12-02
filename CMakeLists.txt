cmake_minimum_required(VERSION 3.22)
project(ErhuPhysical VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is downloaded automatically on the first configure (needs internet + git)
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ErhuPhysical
    COMPANY_NAME               "ErhuLab"
    PRODUCT_NAME               "Erhu Physical"
    IS_SYNTH                   TRUE
    NEEDS_MIDI_INPUT           TRUE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    PLUGIN_MANUFACTURER_CODE   ErLb
    PLUGIN_CODE                Erhu
    FORMATS                    VST3 Standalone
    VST3_CATEGORIES            Instrument Synth
    COPY_PLUGIN_AFTER_BUILD    FALSE)      # set TRUE if you run Visual Studio as administrator

target_sources(ErhuPhysical PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/ErhuEngine.h)

target_compile_definitions(ErhuPhysical PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ErhuPhysical
    PRIVATE juce::juce_audio_utils
    PUBLIC  juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)

# ---- optional: offline engine tests (no JUCE needed):  cmake -DERHU_BUILD_TESTS=ON
option(ERHU_BUILD_TESTS "Build offline engine tests" OFF)
if(ERHU_BUILD_TESTS)
    foreach(t test_engine test_sweep test_onset test_rates)
        add_executable(${t} Tests/${t}.cpp)
    endforeach()
endif()
