cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()

project(PreT VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(PT_FORMATS AU VST3 Standalone)
else()
    set(PT_FORMATS VST3 Standalone)
endif()

juce_add_plugin(PreT
    COMPANY_NAME "Gaetan"
    PLUGIN_MANUFACTURER_CODE Gtan
    PLUGIN_CODE PreT
    FORMATS ${PT_FORMATS}
    PRODUCT_NAME "Pre-T"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx)

target_sources(PreT PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(PreT PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(PreT
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)

option(PT_BUILD_TESTS "Build tests" OFF)
if(PT_BUILD_TESTS)
    add_executable(proc_test Tests/proc_test.cpp)
    target_link_libraries(proc_test PRIVATE PreT juce::juce_audio_utils)
    target_include_directories(proc_test PRIVATE Source)
    add_executable(cmp_test Tests/cmp_test.cpp)
    target_link_libraries(cmp_test PRIVATE PreT juce::juce_audio_utils)
    target_include_directories(cmp_test PRIVATE Source)
    add_executable(snapshot Tests/snapshot.cpp)
    target_link_libraries(snapshot PRIVATE PreT juce::juce_audio_utils)
    target_include_directories(snapshot PRIVATE Source)
endif()
