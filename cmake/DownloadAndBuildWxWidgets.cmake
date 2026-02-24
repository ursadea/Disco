# ============================================================================
# cmake/DownloadAndBuildWxWidgets.cmake
# ============================================================================
# Downloads the official prebuilt wxWidgets binaries for MSVC x64.
# No source compilation required.
#
# Package : wxMSW-3.2.6_vc14x_x64_Dev.7z  (official wxWidgets GitHub release)
# Contents: include/wx/wx.h  (all headers)
#           lib/vc14x_x64_lib/  (Release + Debug static libs)
#
# RULE: MUST NOT call message(FATAL_ERROR).
# A configure-time FATAL_ERROR removes the Build menu from Visual Studio.
# ============================================================================

if(NOT WIN32)
    return()
endif()

set(_WX_VERSION     "3.2.6")
set(_WX_ROOT        "${CMAKE_SOURCE_DIR}/third_party/wxWidgets")
set(_WX_LIBDIR      "${_WX_ROOT}/lib/vc14x_x64_lib")
set(_WX_HEADER      "${_WX_ROOT}/include/wx/wx.h")
set(_WX_CACHE_DIR   "${CMAKE_SOURCE_DIR}/third_party")
set(_WX_ARCHIVE     "${_WX_CACHE_DIR}/wxMSW-${_WX_VERSION}_vc14x_x64_Dev.7z")
set(_WX_URL         "https://github.com/wxWidgets/wxWidgets/releases/download/v${_WX_VERSION}/wxMSW-${_WX_VERSION}_vc14x_x64_Dev.7z")

# Already installed — nothing to do
if(EXISTS "${_WX_HEADER}" AND EXISTS "${_WX_LIBDIR}")
    message(STATUS "  wxWidgets ${_WX_VERSION} prebuilt binaries ready")
    return()
endif()

# Download the prebuilt Dev package
if(NOT EXISTS "${_WX_ARCHIVE}")
    message(STATUS "  Downloading wxWidgets ${_WX_VERSION} prebuilt binaries (headers + static libs)...")
    message(STATUS "    ${_WX_URL}")
    file(MAKE_DIRECTORY "${_WX_CACHE_DIR}")
    file(DOWNLOAD "${_WX_URL}" "${_WX_ARCHIVE}"
         SHOW_PROGRESS
         TIMEOUT 300
         STATUS _DL_STATUS)
    list(GET _DL_STATUS 0 _DL_CODE)
    list(GET _DL_STATUS 1 _DL_MSG)
    if(NOT _DL_CODE EQUAL 0)
        message(WARNING
            "wxWidgets download failed: ${_DL_MSG}\n"
            "  UI build will be disabled.\n"
            "  Delete ${_WX_ARCHIVE} and re-run CMake to retry.")
        return()
    endif()
    message(STATUS "  Downloaded ${_WX_ARCHIVE}")
endif()

# Extract directly into third_party/wxWidgets/
# The Dev package lays out include/ and lib/ at its root, so extracting
# into _WX_ROOT places everything exactly where wxwidgets.cmake expects it.
message(STATUS "  Extracting wxWidgets prebuilt binaries...")
file(MAKE_DIRECTORY "${_WX_ROOT}")
execute_process(
    COMMAND       ${CMAKE_COMMAND} -E tar xf "${_WX_ARCHIVE}"
    WORKING_DIRECTORY "${_WX_ROOT}"
    RESULT_VARIABLE _EX_RESULT
    ERROR_VARIABLE  _EX_ERROR)

if(NOT _EX_RESULT EQUAL 0)
    message(WARNING
        "wxWidgets extraction failed: ${_EX_ERROR}\n"
        "  Delete ${_WX_ARCHIVE} and re-run CMake to retry.")
    return()
endif()

if(EXISTS "${_WX_HEADER}" AND EXISTS "${_WX_LIBDIR}")
    message(STATUS "  wxWidgets ${_WX_VERSION} prebuilt binaries installed at ${_WX_ROOT}")
else()
    message(WARNING
        "wxWidgets archive extracted but expected files not found under ${_WX_ROOT}.\n"
        "  Expected: include/wx/wx.h and lib/vc14x_x64_lib/\n"
        "  Check ${_WX_ROOT} — the archive may use a subdirectory.")
endif()
