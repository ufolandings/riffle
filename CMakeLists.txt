cmake_minimum_required(VERSION 3.22)
project(Riffle VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
option(RIFFLE_BUILD_PLUGIN "Build the plugin targets" ON)
option(RIFFLE_BUILD_TESTS "Build the unit tests" ON)

include(FetchContent)
set(FETCHCONTENT_QUIET ON)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW ON)
FetchContent_Declare(signalsmith-stretch GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git GIT_TAG 1.4.0 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE signalsmith-stretch)

file(GLOB RIFFLE_CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp)

# Core: GUI-free audio logic. INTERFACE so each consumer compiles JUCE once with its own flags.
add_library(RiffleCore INTERFACE)
target_sources(RiffleCore INTERFACE ${RIFFLE_CORE_SOURCES})
target_include_directories(RiffleCore INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(RiffleCore INTERFACE
    juce::juce_core juce::juce_data_structures juce::juce_audio_basics
    juce::juce_audio_formats juce::juce_dsp signalsmith-stretch)
target_compile_definitions(RiffleCore INTERFACE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)

if(RIFFLE_BUILD_PLUGIN)
    juce_add_plugin(Riffle
        COMPANY_NAME "Riffle Audio"
        BUNDLE_ID com.riffleaudio.riffle
        PLUGIN_MANUFACTURER_CODE Rifl
        PLUGIN_CODE Rfl1
        PRODUCT_NAME "Riffle"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        VST3_CATEGORIES Instrument Sampler
        FORMATS VST3 AU Standalone
        COPY_PLUGIN_AFTER_BUILD FALSE)
    file(GLOB RIFFLE_PLUGIN_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin/ui/*.cpp)
    target_sources(Riffle PRIVATE ${RIFFLE_PLUGIN_SOURCES})
    target_link_libraries(Riffle PRIVATE RiffleCore
        juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
    target_compile_definitions(Riffle PUBLIC JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

    # UI screenshot tool (Linux/macOS): renders the editor with a demo loop to a PNG.
    option(RIFFLE_BUILD_SNAPSHOT "Build the UI snapshot tool" OFF)
    if(RIFFLE_BUILD_SNAPSHOT)
        juce_add_console_app(RiffleSnapshot PRODUCT_NAME "RiffleSnapshot")
        target_sources(RiffleSnapshot PRIVATE tools/snapshot.cpp ${RIFFLE_PLUGIN_SOURCES})
        target_include_directories(RiffleSnapshot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
        target_link_libraries(RiffleSnapshot PRIVATE RiffleCore juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra juce::juce_recommended_config_flags)
        target_compile_definitions(RiffleSnapshot PRIVATE JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1 JucePlugin_Name="Riffle")
    endif()
endif()

if(RIFFLE_BUILD_TESTS)
    FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.7.1 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(Catch2)
    juce_add_console_app(RiffleTests PRODUCT_NAME "RiffleTests")
    file(GLOB RIFFLE_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
    target_sources(RiffleTests PRIVATE ${RIFFLE_TEST_SOURCES})
    target_include_directories(RiffleTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(RiffleTests PRIVATE RiffleCore Catch2::Catch2WithMain juce::juce_recommended_config_flags)
    enable_testing()
    add_test(NAME RiffleTests COMMAND RiffleTests)
endif()
