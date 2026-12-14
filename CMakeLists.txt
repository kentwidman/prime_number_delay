cmake_minimum_required(VERSION 3.22)
project(PrimeDelay VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(PrimeDelay
    COMPANY_NAME "Prime Audio"
    PRODUCT_NAME "Prime Delay"
    BUNDLE_ID com.primeaudio.primedelay
    PLUGIN_MANUFACTURER_CODE Prme
    PLUGIN_CODE Prdl
    FORMATS AU VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(PrimeDelay PRIVATE
    Source/DelayVoice.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(PrimeDelay PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PrimeDelay
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Self-check: prime table, collision skipping, scatter, and feedback stability per delay type.
enable_testing()
juce_add_console_app(PrimeDelayTests PRODUCT_NAME "PrimeDelayTests")
target_sources(PrimeDelayTests PRIVATE Tests/Tests.cpp Source/DelayVoice.cpp)
target_include_directories(PrimeDelayTests PRIVATE Source)
target_compile_definitions(PrimeDelayTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(PrimeDelayTests PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)
add_test(NAME PrimeDelayTests COMMAND PrimeDelayTests)
