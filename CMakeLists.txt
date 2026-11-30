cmake_minimum_required(VERSION 3.22)

project(LowTideCE2B
    VERSION 1.0.0
    DESCRIPTION "LowTide CE-2B - Analog BBD Bass Chorus VST3 Plugin for REAPER"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# macOS Universal Binary support when requested
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures for macOS" FORCE)
endif()

option(LOWTIDE_BUILD_TESTS "Build standalone C++ DSP QA test suite" ON)
option(LOWTIDE_COPY_PLUGIN_AFTER_BUILD "Copy built VST3 to system plugin directory" OFF)
set(LOWTIDE_JUCE_TAG "8.0.6" CACHE STRING "JUCE git tag to fetch if JUCE_DIR is not provided")

# ------------------------------------------------------------------------------
# JUCE 8 Dependency (Local path via -DJUCE_DIR=... or automatic FetchContent)
# ------------------------------------------------------------------------------
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "LowTide CE-2B: Using local JUCE at ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    message(STATUS "LowTide CE-2B: Fetching JUCE ${LOWTIDE_JUCE_TAG} via FetchContent")
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${LOWTIDE_JUCE_TAG}
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# ------------------------------------------------------------------------------
# Plugin Target: LowTide CE-2B (VST3 + Standalone, plus AU on macOS)
# ------------------------------------------------------------------------------
set(LOWTIDE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND LOWTIDE_FORMATS AU)
endif()

juce_add_plugin(LowTideCE2B
    COMPANY_NAME                "HGTech Audio"
    COMPANY_WEBSITE             "https://hgtech.info"
    COMPANY_EMAIL               "audio@hgtech.info"
    BUNDLE_ID                   "info.hgtech.lowtidece2b"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD     ${LOWTIDE_COPY_PLUGIN_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE    Hgtc
    PLUGIN_CODE                 Lt2b
    FORMATS                     ${LOWTIDE_FORMATS}
    PRODUCT_NAME                "LowTide CE-2B"
    VST3_CATEGORIES             "Fx|Modulation"
    AU_MAIN_TYPE                "kAudioUnitType_Effect"
    MICROPHONE_PERMISSION_ENABLED FALSE
)

juce_generate_juce_header(LowTideCE2B)

target_sources(LowTideCE2B
    PRIVATE
        plugin/Source/PluginParameters.h
        plugin/Source/DSP/LinkwitzRiley4.h
        plugin/Source/DSP/MN3007BBD.h
        plugin/Source/DSP/LowTideChorusDSP.h
        plugin/Source/PluginProcessor.h
        plugin/Source/PluginProcessor.cpp
        plugin/Source/UI/StompboxLookAndFeel.h
        plugin/Source/UI/StompboxComponents.h
        plugin/Source/PluginEditor.h
        plugin/Source/PluginEditor.cpp
)

target_include_directories(LowTideCE2B
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/plugin/Source"
)

target_compile_definitions(LowTideCE2B
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_link_libraries(LowTideCE2B
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ------------------------------------------------------------------------------
# Standalone C++ DSP QA Test Suite (QA-01 through QA-04)
# ------------------------------------------------------------------------------
if(LOWTIDE_BUILD_TESTS)
    enable_testing()
    add_executable(LowTideCE2B_Tests
        plugin/Tests/DSPTests.cpp
    )
    target_include_directories(LowTideCE2B_Tests
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/plugin/Source"
    )
    target_compile_features(LowTideCE2B_Tests PRIVATE cxx_std_20)
    if(MSVC)
        target_compile_options(LowTideCE2B_Tests PRIVATE /W4 /O2)
    else()
        target_compile_options(LowTideCE2B_Tests PRIVATE -Wall -Wextra -Wpedantic -O2)
    endif()
    add_test(NAME LowTideCE2B_DSP_QA COMMAND LowTideCE2B_Tests)
endif()
