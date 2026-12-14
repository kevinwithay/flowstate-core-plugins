cmake_minimum_required(VERSION 3.22)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" BANGBANG_VERSION_RAW)
list(GET BANGBANG_VERSION_RAW 0 BANGBANG_VERSION)
string(STRIP "${BANGBANG_VERSION}" BANGBANG_VERSION)

project(BANGBANG VERSION ${BANGBANG_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- JUCE ------------------------------------------------------------------
# A checkout beside the app wins. Otherwise walk up and reuse a sibling
# stressor JUCE, so the project can sit anywhere inside Flowstate Core.
if (NOT DEFINED JUCE_PATH)
    if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
        set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
    else ()
        set(_juce_search "${CMAKE_CURRENT_SOURCE_DIR}")
        foreach (_i RANGE 1 4)
            get_filename_component(_juce_search "${_juce_search}" DIRECTORY)
            if (EXISTS "${_juce_search}/stressor/JUCE/CMakeLists.txt")
                set(JUCE_PATH "${_juce_search}/stressor/JUCE")
                break ()
            endif ()
        endforeach ()
        unset(_juce_search)
    endif ()
endif ()

if (NOT JUCE_PATH)
    message(FATAL_ERROR
        "JUCE not found. Clone JUCE into ${CMAKE_CURRENT_SOURCE_DIR}/JUCE, "
        "keep a sibling stressor checkout, or pass -DJUCE_PATH=/path/to/JUCE.")
endif ()

add_subdirectory(${JUCE_PATH} JUCE)

# --- embedded house font ----------------------------------------------------
juce_add_binary_data(BangBangData
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ArchivoBlack-Regular.ttf"
)

# --- plugin -----------------------------------------------------------------
juce_add_plugin(BANGBANG
    PLUGIN_MANUFACTURER_CODE FlSt
    PLUGIN_CODE             BngB
    FORMATS                 AU VST3 Standalone
    PRODUCT_NAME            "BANGBANG"
    COMPANY_NAME            "Flowstate Core"
    BUNDLE_ID               com.flowstatedotcore.bangbang
    ICON_BIG                "${CMAKE_CURRENT_SOURCE_DIR}/Resources/bangbang_icon.png"
    ICON_SMALL              "${CMAKE_CURRENT_SOURCE_DIR}/Resources/bangbang_icon_512.png"
    DESCRIPTION             "Flowstate Core: BANGBANG - transient drum trigger"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES         Fx
)

target_sources(BANGBANG PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/SampleBrowserComponent.cpp
    Source/WaveformComponent.cpp
    Source/Branding.cpp
)

target_include_directories(BANGBANG PRIVATE Source)

target_compile_definitions(BANGBANG PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
)

target_link_libraries(BANGBANG
    PRIVATE
        BangBangData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
)

# Offscreen smoke test + UI renderer (macOS only).
if (APPLE)
    add_executable(BANGBANGPreview
        Test/PreviewMain.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/SampleBrowserComponent.cpp
        Source/WaveformComponent.cpp
        Source/Branding.cpp
    )

    target_include_directories(BANGBANGPreview PRIVATE Source)

    target_compile_definitions(BANGBANGPreview PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_VersionString="${BANGBANG_VERSION}"
        JucePlugin_CompanyName="Flowstate Core"
        JucePlugin_Name="BANGBANG"
    )

    target_link_libraries(BANGBANGPreview PRIVATE
        BangBangData
        juce::juce_audio_utils
        juce::juce_gui_extra
        juce::juce_dsp
    )
endif()
