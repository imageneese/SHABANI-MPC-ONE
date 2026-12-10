cmake_minimum_required(VERSION 3.22)

project(SHABANI_MPC_ONE VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SHABANI_BUILD_TESTS "Build the local DSP unit tests" ON)

# JUCE 8 (se descarga automáticamente la primera vez que se configura)
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SHABANI_MPC_ONE
    COMPANY_NAME "SHABANI"
    PLUGIN_MANUFACTURER_CODE Shba
    PLUGIN_CODE Smp1
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PRODUCT_NAME "SHABANI MPC ONE"
    DESCRIPTION "SHABANI MPC ONE - MPC2000XL-style sampler with Serato Sample workflow"
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

target_sources(SHABANI_MPC_ONE PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(SHABANI_MPC_ONE PRIVATE Source)

target_compile_definitions(SHABANI_MPC_ONE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(SHABANI_MPC_ONE
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_lto_flags
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Tests del núcleo DSP (sin JUCE):
#   cmake --build build --config Release --target shabani_dsp_tests
if(SHABANI_BUILD_TESTS)
    enable_testing()
    add_executable(shabani_dsp_tests EXCLUDE_FROM_ALL Tests/test_dsp.cpp)
    target_include_directories(shabani_dsp_tests PRIVATE Source/Core)
    target_compile_features(shabani_dsp_tests PRIVATE cxx_std_17)
    add_test(NAME dsp_tests COMMAND shabani_dsp_tests)
endif()
