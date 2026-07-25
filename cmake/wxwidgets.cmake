# ============================================================
# cmake/wxwidgets.cmake
# wxWidgets detection and configuration for Disco.
#
# Sets DISCO_WX_FOUND (cache bool) and, when TRUE, populates
# the standard wxWidgets_* variables via FindwxWidgets.cmake.
#
# Expected layout (from prebuilt wxMSW-3.2.6_vc14x_x64_Dev.7z +
#                       wxWidgets-3.2.6-headers.7z):
#
#   third_party/
#     wxWidgets/
#       include/wx/wx.h          ← header root  (from headers package)
#       lib/vc14x_x64_dll/       ← prebuilt Release + Debug libs
#         wxbase32u.lib          (full static object lib)
#         wxmsw32u_core.lib
#         wxbase32ud.lib
#         wxmsw32ud_core.lib
#         mswu/wx/setup.h        ← build config header
#         ...
#
# DownloadAndBuildWxWidgets.cmake populates this layout automatically
# by downloading both packages on first configure.
# ============================================================

message(STATUS "Configuring wxWidgets...")

if(NOT DISCO_BUILD_UI)
    message(STATUS "  ⊘ wxWidgets — skipped (DISCO_BUILD_UI=OFF)")
    set(DISCO_WX_FOUND FALSE CACHE BOOL "wxWidgets found and configured" FORCE)
    return()
endif()

if(NOT WIN32)
    # Linux/macOS: use system wxWidgets (wxGTK on Linux)
    find_package(wxWidgets
        COMPONENTS core base adv
        REQUIRED)

    # Apply wxWidgets compile flags, include dirs and definitions globally
    # (same effect as the Windows path's per-target application, but the standard
    # UsewxWidgets.cmake does this globally and is the safest cross-platform way).
    include(${wxWidgets_USE_FILE})

    set(DISCO_WX_FOUND TRUE CACHE BOOL "wxWidgets found and configured" FORCE)
    message(STATUS "  ✓ wxWidgets configured (system)")
    if(DEFINED wxWidgets_VERSION)
        message(STATUS "    Version  : ${wxWidgets_VERSION}")
    endif()
    message(STATUS "    Libs     : ${wxWidgets_LIBRARIES}")
    return()
endif()

# ── Resolve paths ────────────────────────────────────────────────────────────
set(_wx_root   "${CMAKE_SOURCE_DIR}/third_party/wxWidgets")
set(_wx_libdir "${_wx_root}/lib/vc14x_x64_dll")
set(_wx_header "${_wx_root}/include/wx/wx.h")

# Fallback: if the archives were extracted directly into third_party/ instead
# of third_party/wxWidgets/ (can happen if the working directory was wrong).
if(NOT EXISTS "${_wx_header}" AND
   EXISTS "${CMAKE_SOURCE_DIR}/third_party/include/wx/wx.h")
    set(_wx_root   "${CMAKE_SOURCE_DIR}/third_party")
    set(_wx_libdir "${_wx_root}/lib/vc14x_x64_dll")
    set(_wx_header "${_wx_root}/include/wx/wx.h")
    message(STATUS "  ℹ wxWidgets found in third_party/ (not third_party/wxWidgets/)")
    message(STATUS "    Using: ${_wx_root}")
endif()

# ── Guard: headers must exist ────────────────────────────────────────────────
if(NOT EXISTS "${_wx_header}")
    message(STATUS "  ⊘ wxWidgets headers not found")
    message(STATUS "    Expected : ${_wx_root}/include/wx/wx.h")
    message(STATUS "    They will be downloaded automatically on next configure.")
    set(DISCO_WX_FOUND FALSE CACHE BOOL "wxWidgets found and configured" FORCE)
    return()
endif()

# ── Guard: libraries must exist ──────────────────────────────────────────────
if(NOT EXISTS "${_wx_libdir}")
    message(STATUS "  ⊘ wxWidgets libraries not found")
    message(STATUS "    Expected : ${_wx_libdir}")
    message(STATUS "    They will be downloaded automatically on next configure.")
    set(DISCO_WX_FOUND FALSE CACHE BOOL "wxWidgets found and configured" FORCE)
    return()
endif()

# ── Tell FindwxWidgets.cmake where to look ───────────────────────────────────
# These must be set BEFORE calling find_package.
set(wxWidgets_ROOT_DIR    "${_wx_root}"    CACHE PATH "wxWidgets root" FORCE)
set(wxWidgets_LIB_DIR     "${_wx_libdir}"  CACHE PATH "wxWidgets lib dir" FORCE)
# "mswu" = MSVC / Windows / Unicode build configuration.
# FindwxWidgets looks for mswu/wx/setup.h inside the lib dir, which exists.
set(wxWidgets_CONFIGURATION "mswu" CACHE STRING "wxWidgets config name" FORCE)

# ── Find ─────────────────────────────────────────────────────────────────────
find_package(wxWidgets
    COMPONENTS core base
    QUIET)

if(NOT wxWidgets_FOUND)
    message(STATUS "  ⊘ wxWidgets: find_package did not locate the libraries")
    message(STATUS "    Lib dir : ${_wx_libdir}")
    message(STATUS "    Ensure setup_wxwidgets.ps1 completed without errors.")
    set(DISCO_WX_FOUND FALSE CACHE BOOL "wxWidgets found and configured" FORCE)
    return()
endif()

# ── Activate standard USE_FILE (adds include dirs + compile defs globally) ───
# We intentionally do NOT call include(${wxWidgets_USE_FILE}) here to avoid
# polluting every target's include paths.  We apply settings per-target in
# CMakeLists.txt using the wxWidgets_* variables directly.

set(DISCO_WX_FOUND TRUE CACHE BOOL "wxWidgets found and configured" FORCE)

message(STATUS "  ✓ wxWidgets configured")
if(DEFINED wxWidgets_VERSION)
    message(STATUS "    Version  : ${wxWidgets_VERSION}")
endif()
message(STATUS "    Root     : ${_wx_root}")
message(STATUS "    Lib dir  : ${_wx_libdir}")
message(STATUS "    Libs     : ${wxWidgets_LIBRARIES}")

# Clean up private variables
unset(_wx_root)
unset(_wx_libdir)
unset(_wx_header)
