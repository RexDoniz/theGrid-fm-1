# SPDX-License-Identifier: MPL-2.0
cmake_minimum_required(VERSION 3.16)
project(THE-GRID-Plugin VERSION 0.4.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Repo root paths (single source of truth — zero DSP duplication)
set(GRID_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(GRID_DSP_SRC   "${GRID_REPO_ROOT}/app/dsp/grid.c")

if(NOT EXISTS "${GRID_DSP_SRC}")
    message(FATAL_ERROR "Missing shared DSP engine: ${GRID_DSP_SRC}")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchDPF.cmake")

# Match FM-1 float precision parity (no FMA contraction)
set(GRID_DSP_COMPILE_OPTS)
if(MSVC)
    list(APPEND GRID_DSP_COMPILE_OPTS /fp:precise /O2)
else()
    list(APPEND GRID_DSP_COMPILE_OPTS -ffp-contract=off -O2)
endif()

# Standalone + VST3 + CLAP built directly against ../app/dsp/grid.c
# FORCE_NATIVE_AUDIO_FALLBACK uses WASAPI/WinMM on Windows, CoreAudio/CoreMIDI on macOS,
# and PulseAudio/ALSA on Linux directly — no JACK installation required.
dpf_add_plugin(THE-GRID
    TARGETS jack vst3 clap
    UI_TYPE opengl
    FORCE_NATIVE_AUDIO_FALLBACK
    FILES_COMMON
        "${GRID_DSP_SRC}"
        src/GridEngineBridge.cpp
    FILES_DSP
        src/GridPlugin.cpp
    FILES_UI
        src/GridUI.cpp
)

target_include_directories(THE-GRID PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${GRID_REPO_ROOT}/app/dsp"
    "${GRID_REPO_ROOT}/app"
    "${GRID_REPO_ROOT}/base/include"
)

target_compile_definitions(THE-GRID PUBLIC
    EN_HOST
)

target_compile_options(THE-GRID PRIVATE ${GRID_DSP_COMPILE_OPTS})

if(WIN32)
    target_compile_definitions(THE-GRID PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif()

if(MINGW)
    set(GRID_MINGW_STATIC_FLAGS -static -static-libgcc -static-libstdc++)
    foreach(_t THE-GRID-jack THE-GRID-vst3 THE-GRID-clap)
        if(TARGET "${_t}")
            target_link_options("${_t}" PRIVATE ${GRID_MINGW_STATIC_FLAGS})
        endif()
    endforeach()
    if(TARGET THE-GRID-jack)
        set_target_properties(THE-GRID-jack PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
endif()

# CLI DSP + Resampler verification binary (runs without audio hardware/GUI)
add_executable(plugin_dsp_verify
    tests/plugin_dsp_verify.cpp
    src/GridEngineBridge.cpp
    "${GRID_DSP_SRC}"
)
target_include_directories(plugin_dsp_verify PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${GRID_REPO_ROOT}/app/dsp"
    "${GRID_REPO_ROOT}/app"
    "${GRID_REPO_ROOT}/base/include"
)
target_compile_definitions(plugin_dsp_verify PRIVATE EN_HOST)
target_compile_options(plugin_dsp_verify PRIVATE ${GRID_DSP_COMPILE_OPTS})
if(NOT MSVC)
    target_link_libraries(plugin_dsp_verify PRIVATE m)
endif()
if(MINGW)
    target_link_options(plugin_dsp_verify PRIVATE ${GRID_MINGW_STATIC_FLAGS})
endif()
