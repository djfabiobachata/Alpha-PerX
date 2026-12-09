cmake_minimum_required(VERSION 3.22)

project(AlphaPerX VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

if(MSVC)
    # Static runtime: the plugin does not depend on an installed VC++ redistributable.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(ALPHA_BUILD_TESTS "Build the offline test harness" OFF)
set(ALPHA_JUCE_PATH "" CACHE PATH "Optional path to a local JUCE checkout")

if(ALPHA_JUCE_PATH)
    add_subdirectory(${ALPHA_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(ALPHA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND ALPHA_FORMATS AU)
endif()

juce_add_plugin(AlphaPerX
    COMPANY_NAME                "Alpha"
    COMPANY_WEBSITE             "https://github.com/djfabiobachata/Alpha-PerX"
    BUNDLE_ID                   com.alpha.alphaperx
    PRODUCT_NAME                "Alpha PerX"
    PLUGIN_MANUFACTURER_CODE    Alph
    PLUGIN_CODE                 APrx
    FORMATS                     ${ALPHA_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Drum
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice
    DESCRIPTION                 "Latin percussion generator: guira, bongo and campana for bachata")

file(GLOB ALPHA_SAMPLES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/samples/*.wav)

juce_add_binary_data(AlphaPerXAssets
    HEADER_NAME AlphaAssets.h
    NAMESPACE   AlphaAssets
    SOURCES
        Resources/fonts/Anton-Regular.ttf
        Resources/fonts/AnonymousPro-Bold.ttf
        Resources/fonts/FiraSans-SemiBold.ttf
        ${ALPHA_SAMPLES})

set(ALPHA_SOURCES
    Source/Pattern.cpp
    Source/MidiExport.cpp
    Source/KitLoader.cpp
    Source/PluginProcessor.cpp
    Source/gui/AlphaLookAndFeel.cpp
    Source/gui/Widgets.cpp
    Source/gui/StepGrid.cpp
    Source/gui/PluginEditor.cpp)

target_sources(AlphaPerX PRIVATE ${ALPHA_SOURCES})
target_include_directories(AlphaPerX PRIVATE Source)

set(ALPHA_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_XRANDR=0
    JUCE_USE_XINERAMA=0
    JUCE_USE_XSHM=0
    JUCE_USE_XRENDER=0
    JUCE_USE_XCURSOR=0
    JUCE_JACK=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
    ALPHA_VERSION_STRING="${PROJECT_VERSION}")

target_compile_definitions(AlphaPerX PUBLIC ${ALPHA_DEFINITIONS})

target_link_libraries(AlphaPerX
    PRIVATE
        AlphaPerXAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(ALPHA_BUILD_TESTS)
    juce_add_console_app(AlphaPerXTests PRODUCT_NAME "AlphaPerXTests")
    target_sources(AlphaPerXTests PRIVATE tests/TestMain.cpp ${ALPHA_SOURCES})
    target_include_directories(AlphaPerXTests PRIVATE Source)
    target_compile_definitions(AlphaPerXTests PRIVATE ${ALPHA_DEFINITIONS}
        JucePlugin_Name="Alpha PerX" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=1
        JucePlugin_IsMidiEffect=0 ALPHA_TEST_BUILD=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AlphaPerXTests PRIVATE
        AlphaPerXAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags)

    juce_add_console_app(AlphaPerXHostTest PRODUCT_NAME "AlphaPerXHostTest")
    target_sources(AlphaPerXHostTest PRIVATE tests/HostTest.cpp)
    target_compile_definitions(AlphaPerXHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0)
    target_link_libraries(AlphaPerXHostTest PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
