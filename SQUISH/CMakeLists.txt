cmake_minimum_required(VERSION 3.22)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" SQUISH_VERSION_RAW)
list(GET SQUISH_VERSION_RAW 0 SQUISH_VERSION)
string(STRIP "${SQUISH_VERSION}" SQUISH_VERSION)

project(SQUISH VERSION ${SQUISH_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- JUCE ------------------------------------------------------------------
# Not vendored: put a JUCE checkout in JUCE/ next to this file or in JUCE/ at
# the repo root, or pass -DJUCE_PATH=/path/to/JUCE.
if (NOT DEFINED JUCE_PATH AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif ()

if (NOT DEFINED JUCE_PATH AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE/CMakeLists.txt")
    get_filename_component(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE" ABSOLUTE)
endif ()

if (NOT JUCE_PATH)
    message(FATAL_ERROR
        "JUCE not found. Clone it into ${CMAKE_CURRENT_SOURCE_DIR}/JUCE (gitignored) "
        "or pass -DJUCE_PATH=/path/to/JUCE.")
endif ()

add_subdirectory(${JUCE_PATH} JUCE)

# --- plugin -----------------------------------------------------------------
juce_add_plugin(SQUISH
    PLUGIN_MANUFACTURER_CODE FlSt
    PLUGIN_CODE             Sqsh
    FORMATS                 AU VST3 Standalone
    PRODUCT_NAME            "SQUISH"
    COMPANY_NAME            "FlowState.Core"
    BUNDLE_ID               com.flowstatedotcore.squish
    ICON_BIG                "${CMAKE_CURRENT_SOURCE_DIR}/Resources/squish_icon.png"
    ICON_SMALL              "${CMAKE_CURRENT_SOURCE_DIR}/Resources/squish_icon_512.png"
    DESCRIPTION             "FlowState.Core: SQUISH - character compressor and saturation"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES         Fx
)

target_sources(SQUISH PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_include_directories(SQUISH PRIVATE Source)

target_compile_definitions(SQUISH PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
)

target_link_libraries(SQUISH
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
)

# Offscreen smoke test + UI renderer (macOS only).
if (APPLE)
    add_executable(SQUISHPreview
        Test/PreviewMain.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
    )

    target_include_directories(SQUISHPreview PRIVATE Source)

    target_compile_definitions(SQUISHPreview PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        JucePlugin_VersionString="${SQUISH_VERSION}"
        JucePlugin_Name="SQUISH"
    )

    target_link_libraries(SQUISHPreview PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
        juce::juce_dsp
    )
endif()
