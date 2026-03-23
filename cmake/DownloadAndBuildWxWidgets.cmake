# ============================================================================
# cmake/DownloadAndBuildWxWidgets.cmake
# ============================================================================
# Downloads the official prebuilt wxWidgets binaries for MSVC x64.
# No source compilation required.  Three packages are downloaded:
#
#   wxMSW-3.2.6_vc14x_x64_Dev.7z        - import libs + debug DLLs
#   wxMSW-3.2.6_vc14x_x64_ReleaseDLL.7z - release DLLs (wxmsw32u_*.dll)
#   wxWidgets-3.2.6-headers.7z           - public headers in include/
#
# Together they produce the layout wxwidgets.cmake expects:
#   third_party/wxWidgets/include/wx/wx.h
#   third_party/wxWidgets/lib/vc14x_x64_dll/  (debug + release DLLs + .lib)
#
# RULE: MUST NOT call message(FATAL_ERROR).
# A configure-time FATAL_ERROR removes the Build menu from Visual Studio.
# ============================================================================

if(NOT WIN32)
    return()
endif()

set(_WX_VERSION     "3.2.6")
set(_WX_ROOT        "${CMAKE_SOURCE_DIR}/third_party/wxWidgets")
set(_WX_LIBDIR      "${_WX_ROOT}/lib/vc14x_x64_dll")
set(_WX_HEADER      "${_WX_ROOT}/include/wx/wx.h")
set(_WX_CACHE_DIR   "${CMAKE_SOURCE_DIR}/third_party")

# Sentinel: present only after the ReleaseDLL package has been extracted.
# The Dev package ships import libs for both configs but only debug DLLs.
set(_WX_RELEASE_DLL "${_WX_LIBDIR}/wxmsw32u_core_vc14x_x64.dll")

# Already fully installed -- nothing to do
if(EXISTS "${_WX_HEADER}" AND EXISTS "${_WX_LIBDIR}" AND EXISTS "${_WX_RELEASE_DLL}")
    message(STATUS "  wxWidgets ${_WX_VERSION} prebuilt binaries ready")
    return()
endif()

file(MAKE_DIRECTORY "${_WX_CACHE_DIR}")
file(MAKE_DIRECTORY "${_WX_ROOT}")

# -- Dev package (import libs + debug DLLs) -----------------------------------
set(_WX_LIBS_ARCHIVE "${_WX_CACHE_DIR}/wxMSW-${_WX_VERSION}_vc14x_x64_Dev.7z")
set(_WX_LIBS_URL
    "https://github.com/wxWidgets/wxWidgets/releases/download/v${_WX_VERSION}/wxMSW-${_WX_VERSION}_vc14x_x64_Dev.7z")

if(NOT EXISTS "${_WX_LIBS_ARCHIVE}")
    message(STATUS "  Downloading wxWidgets ${_WX_VERSION} Dev package...")
    message(STATUS "    ${_WX_LIBS_URL}")
    file(DOWNLOAD "${_WX_LIBS_URL}" "${_WX_LIBS_ARCHIVE}"
         SHOW_PROGRESS
         TIMEOUT 300
         STATUS _DL_STATUS)
    list(GET _DL_STATUS 0 _DL_CODE)
    list(GET _DL_STATUS 1 _DL_MSG)
    if(NOT _DL_CODE EQUAL 0)
        message(WARNING
            "wxWidgets Dev package download failed: ${_DL_MSG}\n"
            "  UI build will be disabled.\n"
            "  Delete ${_WX_LIBS_ARCHIVE} and re-run CMake to retry.")
        return()
    endif()
    message(STATUS "  Downloaded ${_WX_LIBS_ARCHIVE}")
endif()

if(NOT EXISTS "${_WX_LIBDIR}")
    message(STATUS "  Extracting wxWidgets Dev package...")
    execute_process(
        COMMAND           ${CMAKE_COMMAND} -E tar xf "${_WX_LIBS_ARCHIVE}"
        WORKING_DIRECTORY "${_WX_ROOT}"
        RESULT_VARIABLE   _EX_RESULT
        ERROR_VARIABLE    _EX_ERROR)
    if(NOT _EX_RESULT EQUAL 0)
        message(WARNING
            "wxWidgets Dev package extraction failed: ${_EX_ERROR}\n"
            "  Delete ${_WX_LIBS_ARCHIVE} and re-run CMake to retry.")
        return()
    endif()
endif()

# -- ReleaseDLL package (release DLLs only) -----------------------------------
# The Dev package does NOT include release-config DLLs (wxmsw32u_*.dll).
# They are shipped in a separate ReleaseDLL archive.
set(_WX_REL_ARCHIVE "${_WX_CACHE_DIR}/wxMSW-${_WX_VERSION}_vc14x_x64_ReleaseDLL.7z")
set(_WX_REL_URL
    "https://github.com/wxWidgets/wxWidgets/releases/download/v${_WX_VERSION}/wxMSW-${_WX_VERSION}_vc14x_x64_ReleaseDLL.7z")

if(NOT EXISTS "${_WX_REL_ARCHIVE}")
    message(STATUS "  Downloading wxWidgets ${_WX_VERSION} ReleaseDLL package...")
    message(STATUS "    ${_WX_REL_URL}")
    file(DOWNLOAD "${_WX_REL_URL}" "${_WX_REL_ARCHIVE}"
         SHOW_PROGRESS
         TIMEOUT 300
         STATUS _DL_STATUS)
    list(GET _DL_STATUS 0 _DL_CODE)
    list(GET _DL_STATUS 1 _DL_MSG)
    if(NOT _DL_CODE EQUAL 0)
        message(WARNING
            "wxWidgets ReleaseDLL package download failed: ${_DL_MSG}\n"
            "  Release builds will start but wx UI will crash at runtime.\n"
            "  Delete ${_WX_REL_ARCHIVE} and re-run CMake to retry.")
    else()
        message(STATUS "  Downloaded ${_WX_REL_ARCHIVE}")
    endif()
endif()

if(EXISTS "${_WX_REL_ARCHIVE}" AND NOT EXISTS "${_WX_RELEASE_DLL}")
    message(STATUS "  Extracting wxWidgets ReleaseDLL package...")
    execute_process(
        COMMAND           ${CMAKE_COMMAND} -E tar xf "${_WX_REL_ARCHIVE}"
        WORKING_DIRECTORY "${_WX_ROOT}"
        RESULT_VARIABLE   _EX_RESULT
        ERROR_VARIABLE    _EX_ERROR)
    if(NOT _EX_RESULT EQUAL 0)
        message(WARNING
            "wxWidgets ReleaseDLL extraction failed: ${_EX_ERROR}\n"
            "  Delete ${_WX_REL_ARCHIVE} and re-run CMake to retry.")
    endif()
endif()

# -- Headers package ----------------------------------------------------------
set(_WX_HDR_ARCHIVE "${_WX_CACHE_DIR}/wxWidgets-${_WX_VERSION}-headers.7z")
set(_WX_HDR_URL
    "https://github.com/wxWidgets/wxWidgets/releases/download/v${_WX_VERSION}/wxWidgets-${_WX_VERSION}-headers.7z")

if(NOT EXISTS "${_WX_HDR_ARCHIVE}")
    message(STATUS "  Downloading wxWidgets ${_WX_VERSION} headers...")
    message(STATUS "    ${_WX_HDR_URL}")
    file(DOWNLOAD "${_WX_HDR_URL}" "${_WX_HDR_ARCHIVE}"
         SHOW_PROGRESS
         TIMEOUT 300
         STATUS _DL_STATUS)
    list(GET _DL_STATUS 0 _DL_CODE)
    list(GET _DL_STATUS 1 _DL_MSG)
    if(NOT _DL_CODE EQUAL 0)
        message(WARNING
            "wxWidgets headers download failed: ${_DL_MSG}\n"
            "  UI build will be disabled.\n"
            "  Delete ${_WX_HDR_ARCHIVE} and re-run CMake to retry.")
        return()
    endif()
    message(STATUS "  Downloaded ${_WX_HDR_ARCHIVE}")
endif()

if(NOT EXISTS "${_WX_HEADER}")
    message(STATUS "  Extracting wxWidgets headers...")
    execute_process(
        COMMAND           ${CMAKE_COMMAND} -E tar xf "${_WX_HDR_ARCHIVE}"
        WORKING_DIRECTORY "${_WX_ROOT}"
        RESULT_VARIABLE   _EX_RESULT
        ERROR_VARIABLE    _EX_ERROR)
    if(NOT _EX_RESULT EQUAL 0)
        message(WARNING
            "wxWidgets headers extraction failed: ${_EX_ERROR}\n"
            "  Delete ${_WX_HDR_ARCHIVE} and re-run CMake to retry.")
        return()
    endif()
endif()

# -- Final check --------------------------------------------------------------
if(EXISTS "${_WX_HEADER}" AND EXISTS "${_WX_LIBDIR}")
    message(STATUS "  wxWidgets ${_WX_VERSION} prebuilt binaries installed at ${_WX_ROOT}")
    if(NOT EXISTS "${_WX_RELEASE_DLL}")
        message(WARNING
            "wxWidgets release DLLs (wxmsw32u_*.dll) were not extracted.\n"
            "  Release builds of DiscoInstaller/DiscoUninstaller will fail to run.\n"
            "  Delete ${_WX_REL_ARCHIVE} and re-run CMake to re-download.")
    endif()
else()
    message(WARNING
        "wxWidgets archives extracted but expected files not found under ${_WX_ROOT}.\n"
        "  Expected: include/wx/wx.h  ->  ${_WX_HEADER}\n"
        "  Expected: lib/vc14x_x64_dll/  ->  ${_WX_LIBDIR}\n"
        "  Check ${_WX_ROOT} for the actual extracted layout.")
endif()
