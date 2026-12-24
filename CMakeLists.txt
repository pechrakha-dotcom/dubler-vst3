cmake_minimum_required(VERSION 3.22)
project(DublerVoxVST3 VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DUBLER_BUILD_PLUGIN "Build JUCE VST3 & Standalone plugin targets" ON)
option(DUBLER_BUILD_TESTS  "Build headless C++ DSP unit tests" ON)

if(DUBLER_BUILD_TESTS)
    add_executable(dubler_dsp_tests tests/dsp_tests.cpp)
    target_include_directories(dubler_dsp_tests PRIVATE src)
    if(MSVC)
        target_compile_options(dubler_dsp_tests PRIVATE /O2 /W4)
    else()
        target_compile_options(dubler_dsp_tests PRIVATE -O2 -Wall -Wextra)
    endif()
endif()

if(DUBLER_BUILD_PLUGIN)
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)

    juce_add_plugin(DublerVox
        COMPANY_NAME                 "DublerVox"
        BUNDLE_ID                    "com.dublervox.vst3"
        IS_SYNTH                     FALSE
        NEEDS_MIDI_INPUT             FALSE
        NEEDS_MIDI_OUTPUT            TRUE
        IS_MIDI_EFFECT               FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS  FALSE
        COPY_PLUGIN_AFTER_BUILD      FALSE
        PLUGIN_MANUFACTURER_CODE     DbVx
        PLUGIN_CODE                  DvX1
        FORMATS                      VST3 Standalone
        PRODUCT_NAME                 "DublerVox"
        VST3_CATEGORIES              "Fx" "Pitch Shift" "Tools"
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT   "DublerVox uses microphone input to convert voice and beatbox into live MIDI."
    )

    target_sources(DublerVox
        PRIVATE
            src/PluginProcessor.cpp
            src/PluginProcessor.h
            src/PluginEditor.cpp
            src/PluginEditor.h
            src/DirectMidiSender.h
            src/dsp/DspCore.h
    )

    target_include_directories(DublerVox PRIVATE src)

    target_compile_definitions(DublerVox
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_DISPLAY_SPLASH_SCREEN=0
    )

    target_link_libraries(DublerVox
        PRIVATE
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags
    )

    if(MSVC)
        target_compile_options(DublerVox PRIVATE /O2 /fp:fast)
    else()
        target_compile_options(DublerVox PRIVATE -O3)
    endif()
endif()
