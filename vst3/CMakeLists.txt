cmake_minimum_required(VERSION 3.22)
project(ReversoVerb VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
if(APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()

include(FetchContent)
FetchContent_Declare(JUCE
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG        8.0.4
  GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

# moduleinfo.json needs to run the built plugin; off when cross-compiling (hosts scan it anyway)
if(CMAKE_CROSSCOMPILING)
  set(REVERSO_VST3_MANIFEST FALSE)
else()
  set(REVERSO_VST3_MANIFEST TRUE)
endif()

option(REVERSO_SNAPSHOT "Build the headless GUI snapshot tool (dev only)" OFF)

juce_add_plugin(ReversoVerb
  COMPANY_NAME            "ReversoAudio"
  PLUGIN_MANUFACTURER_CODE Rvso
  PLUGIN_CODE             Rvb1
  FORMATS                 VST3
  PRODUCT_NAME            "ReversoVerb"
  IS_SYNTH                FALSE
  NEEDS_MIDI_INPUT        FALSE
  VST3_CATEGORIES         Fx Reverb
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_AUTO_MANIFEST      ${REVERSO_VST3_MANIFEST})

target_sources(ReversoVerb PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/ToolLookAndFeel.cpp)

target_compile_definitions(ReversoVerb PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(ReversoVerb
  PRIVATE juce::juce_audio_utils juce::juce_dsp
  PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(REVERSO_HOSTTEST "Build the VST3 host smoke test (dev only)" OFF)
if(REVERSO_HOSTTEST)
  juce_add_console_app(ReversoHostTest PRODUCT_NAME "ReversoHostTest")
  target_sources(ReversoHostTest PRIVATE tools/HostTest.cpp)
  target_compile_definitions(ReversoHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(ReversoHostTest PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()

if(REVERSO_SNAPSHOT)
  juce_add_console_app(ReversoSnapshot PRODUCT_NAME "ReversoSnapshot")
  target_sources(ReversoSnapshot PRIVATE tools/Snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ToolLookAndFeel.cpp)
  target_compile_definitions(ReversoSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="ReversoVerb" JUCE_STANDALONE_APPLICATION=1)
  target_link_libraries(ReversoSnapshot PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
