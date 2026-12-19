cmake_minimum_required(VERSION 3.22)

project(CurveDuck VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- JUCE wird beim ersten Konfigurieren automatisch von GitHub geladen -----
# (alternativ: JUCE selbst klonen und statt FetchContent add_subdirectory(JUCE) nutzen)
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(CurveDuck
    COMPANY_NAME                "CurveDuck"
    PLUGIN_MANUFACTURER_CODE    Cdck
    PLUGIN_CODE                 Cdk1
    FORMATS                     VST3
    PRODUCT_NAME                "CurveDuck"
    VST3_CATEGORIES             Fx Dynamics
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE)   # TRUE würde nach C:\Program Files\Common Files\VST3 kopieren (Admin nötig)

target_sources(CurveDuck PRIVATE
    Source/CurveModel.cpp
    Source/Presets.cpp
    Source/PluginProcessor.cpp
    Source/CurveEditor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(CurveDuck PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(CurveDuck
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
