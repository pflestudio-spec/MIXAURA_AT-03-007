cmake_minimum_required(VERSION 3.22)
project(MixAuraPitchCorrector VERSION 0.3.1 LANGUAGES C CXX)

include(FetchContent)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Signalsmith Stretch depends on Signalsmith Linear. The previous build fetched
# Stretch alone, so signalsmith-linear/stft.h was missing on clean Windows runners.
FetchContent_Declare(SignalsmithLinear
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/linear.git
    GIT_TAG 7bb1c8f36794d6980080ce817c91f8da8fe56a66
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SignalsmithLinear)

FetchContent_Declare(SignalsmithStretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG 88061fd4eda56a2353c5d65c74aa3f4ccf76f9da
    GIT_SHALLOW TRUE)
FetchContent_GetProperties(SignalsmithStretch)
if(NOT signalsmithstretch_POPULATED)
    FetchContent_Populate(SignalsmithStretch)
endif()

juce_add_plugin(MixAuraPitchCorrector
    COMPANY_NAME "Mix Aura"
    BUNDLE_ID com.mixaura.pitchcorrector
    PRODUCT_NAME "Mix Aura Pitch Corrector"
    PLUGIN_MANUFACTURER_CODE MxAu
    PLUGIN_CODE MxPc
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools)

juce_generate_juce_header(MixAuraPitchCorrector)
target_sources(MixAuraPitchCorrector PRIVATE
    Source/PluginProcessor.cpp Source/PluginProcessor.h
    Source/PluginEditor.cpp Source/PluginEditor.h
    Source/PitchEngine.cpp Source/PitchEngine.h)
target_include_directories(MixAuraPitchCorrector PRIVATE
    "${signalsmithstretch_SOURCE_DIR}"
    "${signalsmithstretch_SOURCE_DIR}/dsp")
target_compile_definitions(MixAuraPitchCorrector PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MixAuraPitchCorrector PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_audio_processors
    juce::juce_gui_extra
    signalsmith-linear
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

include(CTest)
if(BUILD_TESTING)
    juce_add_console_app(MixAuraPitchCorrectorAudioTests
        PRODUCT_NAME "Mix Aura Pitch Corrector Audio Tests")
    target_sources(MixAuraPitchCorrectorAudioTests PRIVATE
        tests/PitchEngineAudioTests.cpp
        Source/PitchEngine.cpp)
    juce_generate_juce_header(MixAuraPitchCorrectorAudioTests)
    target_include_directories(MixAuraPitchCorrectorAudioTests PRIVATE
        "${signalsmithstretch_SOURCE_DIR}"
        "${signalsmithstretch_SOURCE_DIR}/dsp")
    target_compile_definitions(MixAuraPitchCorrectorAudioTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MixAuraPitchCorrectorAudioTests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_audio_processors
        signalsmith-linear)
    add_test(NAME MixAuraPitchCorrectorAudioTests COMMAND MixAuraPitchCorrectorAudioTests)
endif()
