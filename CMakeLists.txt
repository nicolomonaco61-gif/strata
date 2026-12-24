cmake_minimum_required(VERSION 3.22)

file(STRINGS VERSION STRATA_VERSION LIMIT_COUNT 1)
project(STRATA VERSION ${STRATA_VERSION})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

if(NOT JUCE_DIR)
  set(JUCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/JUCE)
endif()
add_subdirectory(${JUCE_DIR} juce)

set(STRATA_FORMATS VST3)
if(APPLE)
  list(APPEND STRATA_FORMATS AU)
endif()

juce_add_plugin(STRATA
  COMPANY_NAME "Strata Audio"
  BUNDLE_ID "com.strataaudio.strata"
  PLUGIN_MANUFACTURER_CODE StAu
  PLUGIN_CODE Strt
  PRODUCT_NAME "STRATA"
  VERSION ${STRATA_VERSION}
  FORMATS ${STRATA_FORMATS}
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Fx Spectral
  AU_MAIN_TYPE kAudioUnitType_Effect)

juce_add_binary_data(StrataData SOURCES
  Resources/DispBlack.ttf
  Resources/DispItalic.ttf
  Resources/TightBold.ttf
  Resources/TextMed.ttf)

target_sources(STRATA PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

target_compile_definitions(STRATA PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(STRATA
  PRIVATE StrataData juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# ---- developer-only: render the editor to PNG (not built on CI)
option(STRATA_SNAPSHOT "Build GUI snapshot tool" OFF)
if(STRATA_SNAPSHOT)
  juce_add_console_app(StrataSnapshot PRODUCT_NAME "StrataSnapshot")
  target_sources(StrataSnapshot PRIVATE tools/snapshot.cpp)
  target_compile_definitions(StrataSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(StrataSnapshot PRIVATE STRATA juce::juce_audio_utils juce::juce_dsp)
endif()

option(STRATA_TEARDOWN "Build teardown test (ASan)" OFF)
if(STRATA_TEARDOWN)
  juce_add_console_app(StrataTeardown PRODUCT_NAME "StrataTeardown")
  target_sources(StrataTeardown PRIVATE tools/teardown_test.cpp)
  target_compile_definitions(StrataTeardown PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(StrataTeardown PRIVATE STRATA juce::juce_audio_utils juce::juce_dsp)
endif()
