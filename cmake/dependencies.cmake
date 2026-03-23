# ========================================
# Jester Voice Control System
# Automatic Dependency Management
# ========================================

include(FetchContent)

message(STATUS "========================================")
message(STATUS "Configuring Dependencies")
message(STATUS "========================================")

# ========================================
# nlohmann/json (Header-Only)
# ========================================
message(STATUS "Configuring nlohmann/json...")

# Use newer version that works with CMake 4.x
FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)

# Don't build tests or other extras
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")

FetchContent_MakeAvailable(nlohmann_json)

message(STATUS "  ✓ nlohmann/json configured")

# ========================================
# miniaudio (Header-Only Audio Library)
# ========================================
if(DISCO_BUILD_AUDIO)
    message(STATUS "Configuring miniaudio...")

    # Prefer the copy that ships with the voice engine
    set(_MINIAUDIO_SHIPPED "${CMAKE_SOURCE_DIR}/voice_engine/external/miniaudio/miniaudio.h")
    set(_MINIAUDIO_DOWNLOADED "${CMAKE_SOURCE_DIR}/external/miniaudio/miniaudio.h")

    if(EXISTS "${_MINIAUDIO_SHIPPED}")
        message(STATUS "  ✓ miniaudio.h found (voice_engine/external)")
        set(MINIAUDIO_HEADER "${_MINIAUDIO_SHIPPED}")
        set(MINIAUDIO_FOUND TRUE)
    elseif(EXISTS "${_MINIAUDIO_DOWNLOADED}")
        message(STATUS "  ✓ miniaudio.h found (external/miniaudio)")
        set(MINIAUDIO_HEADER "${_MINIAUDIO_DOWNLOADED}")
        set(MINIAUDIO_FOUND TRUE)
    else()
        set(MINIAUDIO_HEADER "${_MINIAUDIO_DOWNLOADED}")
        file(DOWNLOAD
            "https://raw.githubusercontent.com/mackron/miniaudio/master/miniaudio.h"
            "${MINIAUDIO_HEADER}"
            SHOW_PROGRESS
            STATUS DOWNLOAD_STATUS
            TIMEOUT 60
        )

        list(GET DOWNLOAD_STATUS 0 STATUS_CODE)
        if(NOT STATUS_CODE EQUAL 0)
            message(WARNING "Failed to download miniaudio.h - will retry on next configure")
            set(MINIAUDIO_FOUND FALSE)
        else()
            message(STATUS "  ✓ miniaudio.h downloaded successfully")
            set(MINIAUDIO_FOUND TRUE)
        endif()
    endif()
else()
    message(STATUS "  ⊘ miniaudio skipped (DISCO_BUILD_AUDIO=OFF)")
    set(MINIAUDIO_FOUND FALSE)
endif()

# ========================================
# ONNX Runtime - Provided by Lean JVE
# ========================================
# Voice synthesis and recognition models use ONNX Runtime
# This is now provided by the Lean JVE subsystem
# See: docs/jve/JVE_DETAILED_IMPLEMENTATION.md

# ========================================
# wxWidgets (Phase 4 UI Framework)
# ========================================
# First, automatically download and build wxWidgets if missing
include("${CMAKE_CURRENT_LIST_DIR}/DownloadAndBuildWxWidgets.cmake")

# Then, find wxWidgets and configure it
include("${CMAKE_CURRENT_LIST_DIR}/wxwidgets.cmake")

message(STATUS "========================================")
message(STATUS "Dependency configuration complete")
message(STATUS "========================================")
