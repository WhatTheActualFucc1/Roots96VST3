cmake_minimum_required(VERSION 3.22)

project(Roots96V67 VERSION 6.7.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Поиск или подтягивание JUCE (если уже лежит в build-win/_deps/juce-src, FetchContent подхватит без повторной скачки)
include(FetchContent)
if(NOT DEFINED JUCE_SOURCE_DIR)
    if(EXISTS "${CMAKE_BINARY_DIR}/_deps/juce-src/CMakeLists.txt")
        set(JUCE_SOURCE_DIR "${CMAKE_BINARY_DIR}/_deps/juce-src")
    endif()
endif()

if(DEFINED JUCE_SOURCE_DIR AND EXISTS "${JUCE_SOURCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/juce-subbuild" EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(
        juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(Roots96V67
    COMPANY_NAME "Roots96 Custom Shop"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE R96C
    PLUGIN_CODE R967
    FORMATS VST3
    PRODUCT_NAME "ROOTS-96 V6.7"
)

juce_generate_juce_header(Roots96V67)

target_sources(Roots96V67
    PRIVATE
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
)

# Бинарные ассеты (если папка Assets существует)
set(ROOTS96_ASSETS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Assets")
set(ROOTS96_HAS_ASSETS 0)

if(EXISTS "${ROOTS96_ASSETS_DIR}")
    file(GLOB_RECURSE ROOTS96_ASSET_FILES CONFIGURE_DEPENDS
        "${ROOTS96_ASSETS_DIR}/*.png"
        "${ROOTS96_ASSETS_DIR}/*.jpg"
        "${ROOTS96_ASSETS_DIR}/*.jpeg"
        "${ROOTS96_ASSETS_DIR}/*.wav"
    )
    if(ROOTS96_ASSET_FILES)
        set(ROOTS96_HAS_ASSETS 1)
        juce_add_binary_data(Roots96Assets
            NAMESPACE Roots96BinaryData
            SOURCES ${ROOTS96_ASSET_FILES}
        )
    endif()
endif()

target_compile_definitions(Roots96V67
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        ROOTS96_HAS_BINARY_ASSETS=${ROOTS96_HAS_ASSETS}
)

target_link_libraries(Roots96V67
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(ROOTS96_HAS_ASSETS)
    target_link_libraries(Roots96V67 PRIVATE Roots96Assets)
endif()

if(MSVC)
    target_compile_options(Roots96V67 PRIVATE /utf-8 /MP)
endif()
