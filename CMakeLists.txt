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
  FORMATS VST3
  PRODUCT_NAME "ROOTS-96 V6.7"
  VST3_CATEGORIES Fx Distortion
)

set(ROOTS96_BINARY_SOURCES "")
foreach(asset_file IN ITEMS
  "Assets/background.png"
  "Assets/knob.png"
  "Assets/toggle.png"
)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${asset_file}")
    list(APPEND ROOTS96_BINARY_SOURCES "${asset_file}")
  endif()
endforeach()

if(ROOTS96_BINARY_SOURCES)
  juce_add_binary_data(Roots96Assets
    NAMESPACE Roots96BinaryData
    SOURCES ${ROOTS96_BINARY_SOURCES}
  )
  set_target_properties(Roots96Assets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)
  target_compile_definitions(Roots96V67 PUBLIC ROOTS96_HAS_BINARY_ASSETS=1)
else()
  message(WARNING "No PNG sprites found in Assets/; building Roots96V67 with fallback UI")
  target_compile_definitions(Roots96V67 PUBLIC ROOTS96_HAS_BINARY_ASSETS=0)
endif()

target_sources(Roots96V67 PRIVATE
  Source/Roots96Dsp.h
  Source/PluginProcessor.h
  Source/PluginProcessor.cpp
  Source/PluginEditor.h
  Source/PluginEditor.cpp
)

target_compile_definitions(Roots96V67 PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_HOST=1
)

set(ROOTS96_LIBS
  juce::juce_audio_utils
  juce::juce_dsp
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags
)

if(TARGET Roots96Assets)
  list(PREPEND ROOTS96_LIBS Roots96Assets)
endif()

target_link_libraries(Roots96V67 PRIVATE ${ROOTS96_LIBS})
