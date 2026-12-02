cmake_minimum_required(VERSION 3.22)
project(GalvanoSub4Synth VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")
endif()
if(MSVC)
  # Runtime estatico: el usuario no necesita instalar el redistribuible de Visual C++.
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.9
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(SUB4_FORMATS VST3)
if(APPLE)
  list(APPEND SUB4_FORMATS AU)
endif()

juce_add_plugin(GalvanoSub4
  PRODUCT_NAME "Galvano Sub4 Synth"
  COMPANY_NAME "Galvano"
  BUNDLE_ID "com.galvano.sub4synth"
  PLUGIN_MANUFACTURER_CODE Galv
  PLUGIN_CODE Sb4s
  FORMATS ${SUB4_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Synth
  AU_MAIN_TYPE kAudioUnitType_MusicDevice)

target_sources(GalvanoSub4 PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

target_compile_definitions(GalvanoSub4 PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GalvanoSub4
  PRIVATE
    juce::juce_audio_processors
    juce::juce_gui_basics
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Evita avisos de estilo del motor DSP (comparaciones exactas intencionales y switches parciales).
target_compile_options(GalvanoSub4 PRIVATE
  $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wno-switch-enum -Wno-float-equal>)

# Prueba del procesador completo (opcional): cmake -DSUB4_BUILD_TESTS=ON
option(SUB4_BUILD_TESTS "Compilar la prueba del procesador" OFF)
if(SUB4_BUILD_TESTS)
  juce_add_console_app(Sub4ProcessorTest PRODUCT_NAME "Sub4ProcessorTest")
  target_sources(Sub4ProcessorTest PRIVATE Tests/processor_test.cpp)
  target_compile_definitions(Sub4ProcessorTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
  target_link_libraries(Sub4ProcessorTest PRIVATE GalvanoSub4
    juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
