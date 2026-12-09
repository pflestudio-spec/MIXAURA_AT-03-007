cmake_minimum_required(VERSION 3.22)

project(AutoTune007 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)
# Static MSVC runtime: no Visual C++ Redistributable needed on the user's machine
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(AT007_BUILD_TESTS "Build the offline DSP test executable" ON)

# ---- JUCE: use a local copy with -DJUCE_DIR=path, otherwise download JUCE 8 ----
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(AutoTune007
    COMPANY_NAME "Mix Aura"
    PLUGIN_MANUFACTURER_CODE MxAu
    PLUGIN_CODE At07
    FORMATS VST3 Standalone
    PRODUCT_NAME "MIXAURA AT 2001"
    BUNDLE_ID "com.mixaura.at2001"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Pitch\ Shift)

set(DSP_SOURCES
    Source/DSP/TuneEngine.cpp
    Source/PitchDetection/YinPitchDetector.cpp
    Source/PitchCorrection/ScaleQuantizer.cpp
    Source/PitchCorrection/PitchCorrector.cpp
    Source/PitchCorrection/PsolaShifter.cpp)

target_sources(AutoTune007 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/GUI/AuraLookAndFeel.cpp
    Source/GUI/VirtualKeyboard.cpp
    Source/GUI/ActivationPanel.cpp
    Source/Licensing/RemoteLicenseClient.cpp
    Source/Licensing/FaazeLease.cpp
    Source/Licensing/Ed25519Verifier.cpp
    ${DSP_SOURCES})

target_compile_definitions(AutoTune007 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(AutoTune007
    PRIVATE
        juce::juce_audio_utils
        juce::juce_cryptography
        OpenSSL::Crypto
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(WIN32)
    target_link_libraries(AutoTune007 PRIVATE Crypt32)
endif()

if(AT007_BUILD_TESTS)
    enable_testing()

    add_executable(AutoTune007Tests tests/OfflineTest.cpp ${DSP_SOURCES})
    add_test(NAME AutoTune007DSP COMMAND AutoTune007Tests)
    add_executable(AutoTune007AudioTests tests/AudioQualityTest.cpp ${DSP_SOURCES})
    add_test(NAME AutoTune007Audio COMMAND AutoTune007AudioTests)
    add_executable(AutoTune007RealtimeTests tests/RealtimeSafetyTest.cpp ${DSP_SOURCES})
    add_test(NAME AutoTune007Realtime COMMAND AutoTune007RealtimeTests)

    # Presets are plain, allocation-free configuration data and can be checked
    # without instantiating the JUCE plugin or changing the DSP implementation.
    add_executable(AutoTune007PresetTests tests/VocalPresetsTest.cpp)
    add_test(NAME AutoTune007Presets COMMAND AutoTune007PresetTests)

    add_executable(AutoTune007LicenseCryptoTests
        tests/FaazeEd25519Test.cpp
        Source/Licensing/Ed25519Verifier.cpp)
    target_link_libraries(AutoTune007LicenseCryptoTests PRIVATE OpenSSL::Crypto)
    add_test(NAME AutoTune007LicenseCrypto COMMAND AutoTune007LicenseCryptoTests)

    add_executable(AutoTune007AudioFileRenderer tests/AudioFileRender.cpp ${DSP_SOURCES})

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME AutoTune007RemoteLicenseSecurity
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/remote_license_security_check.py)
    endif()

    set_tests_properties(
        AutoTune007DSP AutoTune007Audio AutoTune007Realtime AutoTune007Presets
        AutoTune007LicenseCrypto
        PROPERTIES TIMEOUT 180)
    if(Python3_Interpreter_FOUND)
        set_tests_properties(AutoTune007RemoteLicenseSecurity PROPERTIES TIMEOUT 30)
    endif()
endif()
