cmake_minimum_required(VERSION 3.22)

# Static MSVC runtime -> no Visual C++ redistributable needed on the target PC
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(VX1010 VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is cloned into external/JUCE by the GitHub workflow (or pass -DJUCE_DIR=...)
if(NOT DEFINED JUCE_DIR)
    set(JUCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE)
endif()
add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)

# Optional Norrsken logo: drop Resources/norrsken_logo.png in the repo and it is used in the header + as app icon
set(VX_LOGO ${CMAKE_CURRENT_SOURCE_DIR}/Resources/norrsken_logo.png)
set(VX_ICON_ARGS "")
if(EXISTS ${VX_LOGO})
    set(VX_ICON_ARGS ICON_BIG ${VX_LOGO})
endif()

juce_add_plugin(VX1010
    COMPANY_NAME "Norrsken"
    BUNDLE_ID com.norrsken.vx1010
    ${VX_ICON_ARGS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Nrsk
    PLUGIN_CODE Vx10
    FORMATS VST3 Standalone
    PRODUCT_NAME "VX-1010 Vocoder"
    VST3_CATEGORIES Instrument Synth
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "VX-1010 uses the microphone as the vocoder voice.")

juce_generate_juce_header(VX1010)

target_sources(VX1010 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_include_directories(VX1010 PRIVATE Source)

if(EXISTS ${VX_LOGO})
    juce_add_binary_data(VX1010Assets SOURCES ${VX_LOGO})
    target_link_libraries(VX1010 PRIVATE VX1010Assets)
    target_compile_definitions(VX1010 PUBLIC NORRSKEN_HAS_LOGO=1)
endif()

target_compile_definitions(VX1010 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VX1010
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
