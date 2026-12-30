# SPDX-License-Identifier: MPL-2.0
# Fetch DISTRHO Plugin Framework (DPF) pinned to a specific commit without modifying base/ or .gitmodules.
include(FetchContent)

set(DPF_GIT_REPO "https://github.com/DISTRHO/DPF.git" CACHE STRING "DPF git repository URL")
set(DPF_GIT_TAG  "b2db699be0a10fb06690313ac5e097bfb4fe5d66" CACHE STRING "DPF pinned commit hash")

# Enable NanoVG support inside DGL when requested
set(DPF_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(DPF_BUILD_TESTS    OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    dpf
    GIT_REPOSITORY ${DPF_GIT_REPO}
    GIT_TAG        ${DPF_GIT_TAG}
    GIT_SHALLOW    FALSE
    GIT_SUBMODULES_RECURSE TRUE
)

FetchContent_MakeAvailable(dpf)
