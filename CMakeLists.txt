cmake_minimum_required(VERSION 3.24)

project(nepi
    VERSION 0.1.0
    DESCRIPTION "Piano-SSM XL (44.1kHz Multi-Head) Windows synth"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(NEPI_BUILD_SMOKE_TEST "Build PianoSSM_SmokeTest" ON)
option(NEPI_DOWNLOAD_ONNXRUNTIME "Download ONNX Runtime prebuilt (Windows x64)" ON)

if(EXISTS "${CMAKE_SOURCE_DIR}/VERSION")
    file(READ "${CMAKE_SOURCE_DIR}/VERSION" NEPI_VERSION_RAW)
    string(STRIP "${NEPI_VERSION_RAW}" NEPI_VERSION)
else()
    set(NEPI_VERSION "${PROJECT_VERSION}")
endif()
message(STATUS "nepi version: ${NEPI_VERSION}")

# ---------------------------------------------------------------------------
# JUCE (FetchContent)
# ---------------------------------------------------------------------------
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE
)

set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(JUCE_BUILD_EXTRAS   OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(juce)

# ---------------------------------------------------------------------------
# ONNX Runtime Windows x64 SDK (configure-time download or override)
# ---------------------------------------------------------------------------
set(ONNXRUNTIME_VERSION "1.20.1" CACHE STRING "ONNX Runtime version")
set(ONNXRUNTIME_ROOT "" CACHE PATH "ONNX Runtime root (optional)")

if(WIN32 AND NEPI_DOWNLOAD_ONNXRUNTIME AND ONNXRUNTIME_ROOT STREQUAL "")
    set(_ort_name "onnxruntime-win-x64-${ONNXRUNTIME_VERSION}")
    set(_ort_url  "https://github.com/microsoft/onnxruntime/releases/download/v${ONNXRUNTIME_VERSION}/${_ort_name}.zip")
    set(_ort_dir  "${CMAKE_BINARY_DIR}/_deps/onnxruntime")
    set(_ort_zip  "${_ort_dir}/${_ort_name}.zip")
    set(_ort_root "${_ort_dir}/${_ort_name}")

    if(NOT EXISTS "${_ort_root}/include/onnxruntime_cxx_api.h")
        message(STATUS "Downloading ONNX Runtime ${ONNXRUNTIME_VERSION}...")
        file(MAKE_DIRECTORY "${_ort_dir}")
        file(DOWNLOAD "${_ort_url}" "${_ort_zip}" SHOW_PROGRESS STATUS _st TLS_VERIFY ON)
        list(GET _st 0 _code)
        if(NOT _code EQUAL 0)
            list(GET _st 1 _msg)
            message(FATAL_ERROR "ONNX Runtime download failed: ${_msg}")
        endif()
        file(ARCHIVE_EXTRACT INPUT "${_ort_zip}" DESTINATION "${_ort_dir}")
    endif()
    set(ONNXRUNTIME_ROOT "${_ort_root}")
endif()

set(NEPI_HAS_ONNXRUNTIME OFF)
if(ONNXRUNTIME_ROOT AND EXISTS "${ONNXRUNTIME_ROOT}/include/onnxruntime_cxx_api.h")
    find_library(ONNXRUNTIME_LIB NAMES onnxruntime PATHS "${ONNXRUNTIME_ROOT}/lib" NO_DEFAULT_PATH)
    if(ONNXRUNTIME_LIB)
        set(NEPI_HAS_ONNXRUNTIME ON)
        set(ONNXRUNTIME_INCLUDE_DIR "${ONNXRUNTIME_ROOT}/include")
        message(STATUS "ONNX Runtime: ${ONNXRUNTIME_ROOT}")
    endif()
endif()
if(NOT NEPI_HAS_ONNXRUNTIME)
    message(WARNING "ONNX Runtime not found — building without ORT link")
endif()

# ---------------------------------------------------------------------------
# Plugin: Standalone + VST3
# ---------------------------------------------------------------------------
juce_add_plugin(nepi
    COMPANY_NAME "nepi"
    BUNDLE_ID "com.nepi.pianossm"
    PLUGIN_MANUFACTURER_CODE Nepi
    PLUGIN_CODE Pssm
    FORMATS Standalone VST3
    PRODUCT_NAME "nepi"
    PLUGIN_NAME "nepi Piano-SSM XL"
    DESCRIPTION "Piano-SSM XL 44.1kHz Multi-Head"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
)

target_sources(nepi PRIVATE
    src/PluginProcessor.cpp
    src/PluginProcessor.h
    src/PluginEditor.cpp
    src/PluginEditor.h
    src/PianoSSMEngine.cpp
    src/PianoSSMEngine.h
)

target_compile_definitions(nepi
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        NEPI_VERSION="${NEPI_VERSION}"
)

target_include_directories(nepi PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(nepi
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(NEPI_HAS_ONNXRUNTIME)
    target_include_directories(nepi PRIVATE "${ONNXRUNTIME_INCLUDE_DIR}")
    target_link_libraries(nepi PRIVATE "${ONNXRUNTIME_LIB}")
    target_compile_definitions(nepi PRIVATE NEPI_HAS_ONNXRUNTIME=1)
    if(WIN32 AND EXISTS "${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll")
        add_custom_command(TARGET nepi POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll"
                "$<TARGET_FILE_DIR:nepi>"
        )
    endif()
else()
    target_compile_definitions(nepi PRIVATE NEPI_HAS_ONNXRUNTIME=0)
endif()

# ---------------------------------------------------------------------------
# Headless smoke test (no JUCE dependency)
# ---------------------------------------------------------------------------
if(NEPI_BUILD_SMOKE_TEST)
    add_executable(PianoSSM_SmokeTest
        src/smoke_test.cpp
        src/PianoSSMEngine.cpp
        src/PianoSSMEngine.h
    )
    target_include_directories(PianoSSM_SmokeTest PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_compile_definitions(PianoSSM_SmokeTest PRIVATE NEPI_VERSION="${NEPI_VERSION}")

    if(NEPI_HAS_ONNXRUNTIME)
        target_include_directories(PianoSSM_SmokeTest PRIVATE "${ONNXRUNTIME_INCLUDE_DIR}")
        target_link_libraries(PianoSSM_SmokeTest PRIVATE "${ONNXRUNTIME_LIB}")
        target_compile_definitions(PianoSSM_SmokeTest PRIVATE NEPI_HAS_ONNXRUNTIME=1)
        if(WIN32 AND EXISTS "${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll")
            add_custom_command(TARGET PianoSSM_SmokeTest POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${ONNXRUNTIME_ROOT}/lib/onnxruntime.dll"
                    "$<TARGET_FILE_DIR:PianoSSM_SmokeTest>"
            )
        endif()
    else()
        target_compile_definitions(PianoSSM_SmokeTest PRIVATE NEPI_HAS_ONNXRUNTIME=0)
    endif()

    set_target_properties(PianoSSM_SmokeTest PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/smoke"
    )
endif()

message(STATUS "Configured nepi ${NEPI_VERSION} ORT=${NEPI_HAS_ONNXRUNTIME}")
