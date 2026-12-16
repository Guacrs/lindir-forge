cmake_minimum_required(VERSION 3.22)

if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(LindirForge
    VERSION 0.1.0
    DESCRIPTION "Lindir Forge"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# JUCE 7 is dual-licensed GPL-3.0 / commercial. JUCE 8 and later are AGPL-3.0.
# This personal-use project stays on the GPL line, like the other Lindir
# plug-ins.
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 7.0.14-security
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.9.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)

add_library(LindirForgeCore STATIC
    Source/DSP/Filters.cpp
    Source/DSP/Oversampler.cpp
    Source/DSP/Shaper.cpp
    Source/DSP/ForgeEngine.cpp
    Source/State/PluginState.cpp
    Source/PluginProcessor.cpp
    Source/UI/PluginEditor.cpp
    Source/UI/ForgeLook.cpp)

target_include_directories(LindirForgeCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Source")

target_compile_definitions(LindirForgeCore
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LindirForgeCore
    PUBLIC
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
    PRIVATE
        juce::juce_recommended_warning_flags)

set_target_properties(LindirForgeCore PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Audio Unit only. VST3, AAX, and standalone are intentionally not built.
if(APPLE)
    juce_add_plugin(LindirForge
        COMPANY_NAME "Guacrs"
        COMPANY_COPYRIGHT "Copyright (c) 2026 Guacrs"
        BUNDLE_ID com.guacrs.lindirforge
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Guac
        PLUGIN_CODE Lnfg
        FORMATS AU
        PRODUCT_NAME "Lindir Forge"
        PLUGIN_NAME "Lindir Forge"
        AU_MAIN_TYPE kAudioUnitType_Effect
        AU_EXPORT_PREFIX LindirForge
        DESCRIPTION "Lindir Forge")

    target_sources(LindirForge PRIVATE Source/PluginEntry.cpp)

    target_compile_definitions(LindirForge
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(LindirForge
        PUBLIC
            LindirForgeCore
            juce::juce_recommended_config_flags
        PRIVATE
            juce::juce_recommended_warning_flags)
else()
    message(STATUS "Lindir Forge Audio Unit is built on macOS only. Configuring the unit tests.")
endif()

foreach(pair Screenshot:Fsht Measure:Fmes)
    string(REPLACE ":" ";" parts ${pair})
    list(GET parts 0 tool)
    list(GET parts 1 code)
    juce_add_console_app(LindirForge${tool}
        PRODUCT_NAME "LindirForge${tool}"
        COMPANY_NAME "Guacrs"
        BUNDLE_ID com.guacrs.lindirforge.${tool}
        PLUGIN_MANUFACTURER_CODE Guac
        PLUGIN_CODE ${code}
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE)
    target_compile_definitions(LindirForge${tool} PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(LindirForge${tool}
        PRIVATE
            LindirForgeCore
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endforeach()

target_sources(LindirForgeScreenshot PRIVATE tools/RenderEditor.cpp)
target_sources(LindirForgeMeasure PRIVATE tools/Measure.cpp)

add_executable(LindirForgeTests
    tests/Main.cpp
    tests/FilterTests.cpp
    tests/EngineTests.cpp
    tests/PluginTests.cpp
    tests/UiTests.cpp)

target_link_libraries(LindirForgeTests
    PRIVATE
        LindirForgeCore
        Catch2::Catch2)

include(CTest)
include(Catch)
catch_discover_tests(LindirForgeTests)
