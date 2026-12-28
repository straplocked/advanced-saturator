cmake_minimum_required(VERSION 3.25)

# Deployment target must be set before project() to propagate to all sub-builds
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary")
endif()

set(ADVANCED_SATURATOR_VERSION_MAJOR 0)
set(ADVANCED_SATURATOR_VERSION_MINOR 1)
set(ADVANCED_SATURATOR_VERSION_PATCH 0)

project(AdvancedSaturator
    VERSION ${ADVANCED_SATURATOR_VERSION_MAJOR}.${ADVANCED_SATURATOR_VERSION_MINOR}.${ADVANCED_SATURATOR_VERSION_PATCH}
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Compiler-specific flags (must be after project() so compiler is detected)
include(cmake/PlatformDefaults.cmake)

# JUCE
add_subdirectory(JUCE)

# Shared code for the Advanced plugins (fonts, UI helpers, analyzer)
add_subdirectory(libs/pfs-core)

# CLAP support
set(CLAP_JUCE_EXTENSIONS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/libs/clap-juce-extensions" CACHE STRING "")
if(EXISTS "${CLAP_JUCE_EXTENSIONS_DIR}/CMakeLists.txt")
    add_subdirectory(${CLAP_JUCE_EXTENSIONS_DIR} clap-juce-extensions)
    set(HAS_CLAP TRUE)
else()
    message(STATUS "clap-juce-extensions not found, CLAP format will not be built")
    set(HAS_CLAP FALSE)
endif()

# Plugin formats
set(FORMATS Standalone VST3)
if(APPLE)
    list(APPEND FORMATS AU)
endif()
if(DEFINED AAX_SDK_PATH)
    juce_set_aax_sdk_path(${AAX_SDK_PATH})
    list(APPEND FORMATS AAX)
endif()

# --- Plugin Target ---
juce_add_plugin(AdvancedSaturator
    COMPANY_NAME "AdvancedSaturator"
    BUNDLE_ID "com.advancedsaturator.advancedsaturator"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "The standalone app plays your microphone or instrument through the saturator."
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE AStP
    PLUGIN_CODE Adst
    FORMATS ${FORMATS}
    PRODUCT_NAME "Advanced Saturator"
    VST3_CATEGORIES "Fx" "Distortion"
    AU_MAIN_TYPE "kAudioUnitType_Effect"
    AAX_CATEGORY "AAX_ePlugInCategory_Harmonic"
)

# CLAP extension
if(HAS_CLAP)
    clap_juce_extensions_plugin(
        TARGET AdvancedSaturator
        CLAP_ID "com.advancedsaturator.advancedsaturator"
        CLAP_FEATURES "audio-effect" "distortion" "multi-effects"
        CLAP_PROCESS_EVENTS_RESOLUTION_SAMPLES 64
        CLAP_USE_JUCE_PARAMETER_RANGES DISCRETE
    )
endif()

# Sign the finished bundles for use on this Mac. JUCE only does so for the copies it installs.
if(APPLE)
    foreach(format IN ITEMS VST3 AU CLAP Standalone)
        if(TARGET AdvancedSaturator_${format})
            add_custom_command(TARGET AdvancedSaturator_${format} POST_BUILD
                COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:AdvancedSaturator_${format}>"
                VERBATIM)
        endif()
    endforeach()
endif()

# --- Binary Data (fonts) ---

# --- Source Files ---
file(GLOB_RECURSE SourceFiles CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/*.h"
)
target_sources(AdvancedSaturator PRIVATE ${SourceFiles})
target_include_directories(AdvancedSaturator PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source")

# --- JUCE Module Dependencies ---
target_link_libraries(AdvancedSaturator
    PRIVATE
        pfs_core
        pfs_core_fonts
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_opengl
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# --- Preprocessor Definitions ---
target_compile_definitions(AdvancedSaturator
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=0
    PRIVATE
        ADVANCED_SATURATOR_VERSION="${PROJECT_VERSION}"
)

# --- Fast math for DSP performance ---
if(NOT MSVC)
    target_compile_options(AdvancedSaturator PRIVATE -ffast-math -fno-finite-math-only)
else()
    target_compile_options(AdvancedSaturator PRIVATE /fp:fast)
endif()

# --- Testing ---
option(ADVANCED_SATURATOR_BUILD_TESTS "Build tests" OFF)
if(ADVANCED_SATURATOR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
