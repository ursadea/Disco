# ============================================================
# cmake/wxwidgets.cmake
# wxWidgets detection and configuration for Disco.
#
# Sets DISCO_WX_FOUND (cache bool) and, when TRUE, populates
# the standard wxWidgets_* variables via FindwxWidgets.cmake.
#
# Expected layout (from prebuilt wxMSW-3.2.6_vc14x_x64_Dev.7z):
#
#   third_party/
#     wxWidgets/
#       include/wx/wx.h          ← header root
#       lib/vc14x_x64_lib/       ← prebuilt static Release + Debug libs
#         wxbase32u.lib
#         wxmsw32u_core.lib
#         wxbase32ud.lib
#         wxmsw32ud_core.lib
#         ...
#
# DownloadAndBuildWxWidgets.cmake populates this layout automatically
# by downloading the official prebuilt binaries on first configure.
# ============================================================

# wxWidgets is Windows-only for this project
if(NOT WIN32)
    message(STATUS "  ⊘ wxWidgets — skipped (non-Windows build)")
    set(DISCO_WX_FOUND FALSE CACHE BOOL "wxWidgets found and configured" FORCE)
    return()
endif()

message(STATUS "Configuring wxWidgets...")

# ── Resolve paths ────────────────────────────────────────────────────────────
set(_wx_root   "${CMAKE_SOURCE_DIR}/third_party/wxWidgets")
set(_wx_libdir "${_wx_root}/lib/vc_x64_lib")
set(_wx_header "${_wx_root}/include/wx/wx.h")

# Fallback: source may have been extracted directly into third_party/
# (GitHub ZIP for wxWidgets extracts without a top-level subdirectory on some
#  versions, landing files straight in third_party/ instead of third_party/wxWidgets/).
if(NOT EXISTS "${_wx_header}" AND
   EXISTS "${CMAKE_SOURCE_DIR}/third_party/include/wx/wx.h")
    set(_wx_root   "${CMAKE_SOURCE_DIR}/third_party")
    set(_wx_libdir "${_wx_root}/lib/vc_x64_lib")
    set(_wx_header "${_wx_root}/include/wx/wx.h")
    message(STATUS "  ℹ wxWidgets source found in third_party/ (not third_party/wxWidgets/)")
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
# "mswu" = MSVC / Windows / Unicode / static  (FindwxWidgets appends 'd' for debug)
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
