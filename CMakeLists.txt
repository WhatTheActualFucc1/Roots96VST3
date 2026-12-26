cmake_minimum_required(VERSION 3.22)
project(Roots96V67 VERSION 6.7.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
  juce
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.6
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(juce)

juce_add_plugin(Roots96V67
  COMPANY_NAME "CustomJSFX"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD TRUE
  FORMATS VST3 Standalone
  PRODUCT_NAME "ROOTS-96 V6.7"
  VST3_CATEGORIES Fx Distortion
)

target_sources(Roots96V67 PRIVATE
  Source/Roots96Dsp.h
  Source/PluginProcessor.h
  Source/PluginProcessor.cpp
  Source/PluginEditor.h
  Source/PluginEditor.cpp
)

set(ASIO_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/asiosdk" CACHE PATH "Path to Steinberg ASIO SDK")

target_compile_definitions(Roots96V67 PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_HOST=1
)

if(WIN32 AND EXISTS "${ASIO_SDK_DIR}/common/iasiodrv.h")
  message(STATUS "Enabling ASIO support using SDK at: ${ASIO_SDK_DIR}")
  target_compile_definitions(Roots96V67 PUBLIC
    JUCE_ASIO=1
  )
  target_include_directories(Roots96V67 PRIVATE
    "${ASIO_SDK_DIR}/common"
  )
elseif(WIN32)
  message(WARNING "ASIO SDK not found at ${ASIO_SDK_DIR}; building Standalone without ASIO")
endif()

target_link_libraries(Roots96V67 PRIVATE
  juce::juce_audio_devices
  juce::juce_audio_utils
  juce::juce_dsp
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags
)
