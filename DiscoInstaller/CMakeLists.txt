cmake_minimum_required(VERSION 3.20)

project(DiscoInstaller VERSION 1.0.0 LANGUAGES C CXX RC)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# DiscoInstaller requires 64-bit Windows
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "DiscoInstaller requires a 64-bit build. Please use a 64-bit generator (e.g., -A x64 for Visual Studio).")
endif()

# C++20 standard (match main Disco project)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# MSVC-specific settings
if(MSVC)
    # Unicode support
    add_compile_definitions(UNICODE _UNICODE)

    # Warning level
    add_compile_options(/W4)

    # Match main project CRT settings (/MD, /MDd)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

    # Windows subsystem (no console window)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} /SUBSYSTEM:WINDOWS")
endif()

# ============================================================================
# Payload Embedding Configuration
# Add here: payload packaging tool selection and top-level enable/disable switch
# ============================================================================
option(DISCO_EMBED_PAYLOAD "Embed packaged installer payload into installer resources" ON)

# ============================================================================
# DISCO_PAYLOAD_BIN_DIR — source of the binaries staged into the payload.
#
# The installer payload must always contain RELEASE binaries.  Debug builds
# link against non-redistributable debug CRT DLLs (VCRUNTIME140D, ucrtbased)
# which cannot be shipped and are absent on end-user machines.
#
# Default: the x64-release build output bin/ directory.
# Override at configure time:
#   cmake --preset x64-debug -DDISCO_PAYLOAD_BIN_DIR=C:/path/to/release/bin
# ============================================================================
set(DISCO_PAYLOAD_BIN_DIR
    "${CMAKE_SOURCE_DIR}/out/build/x64-release/bin"
    CACHE PATH "Path to the RELEASE bin/ directory whose binaries are staged into the installer payload.")

if(DISCO_EMBED_PAYLOAD)
    # Verify required release binaries exist in payload source directory
    if(NOT EXISTS "${DISCO_PAYLOAD_BIN_DIR}/DiscoFlightAssistant.exe")
        message(WARNING
            "DISCO_PAYLOAD_BIN_DIR does not contain DiscoFlightAssistant.exe:\n"
            "  ${DISCO_PAYLOAD_BIN_DIR}\n"
            "Build the x64-release preset first:\n"
            "  cmake --preset x64-release\n"
            "  cmake --build out/build/x64-release\n"
            "Then re-run cmake --preset x64-debug to regenerate the installer payload.")
    endif()

    # Check for required wxWidgets runtime DLLs (needed by uninstaller)
    foreach(_wx_dll IN ITEMS
            "wxbase32u_vc14x_x64.dll"
            "wxmsw32u_core_vc14x_x64.dll"
            "wxmsw32u_adv_vc14x_x64.dll")
        if(NOT EXISTS "${DISCO_PAYLOAD_BIN_DIR}/${_wx_dll}")
            message(WARNING
                "wxWidgets DLL '${_wx_dll}' not found in DISCO_PAYLOAD_BIN_DIR:\n"
                "  ${DISCO_PAYLOAD_BIN_DIR}\n"
                "The uninstaller will require this DLL. Ensure you have built\n"
                "DiscoFlightAssistant in Release mode and that wxWidgets is properly\n"
                "configured. The build system should have copied these DLLs to the\n"
                "release bin/ directory automatically.")
        endif()
    endforeach()
endif()

set(VCREDIST_PATH "" CACHE FILEPATH
    "Path to vc_redist.x64.exe. Leave empty to omit from installer payload.")

if(DISCO_EMBED_PAYLOAD)
    # Add here: 7-Zip detection used by payload packaging custom commands
    find_program(SEVENZIP_EXECUTABLE
        NAMES 7z
        PATHS
            "C:/Program Files/7-Zip"
            "C:/Program Files (x86)/7-Zip"
        DOC "Path to 7-Zip command line executable"
    )

    if(NOT SEVENZIP_EXECUTABLE)
        message(FATAL_ERROR
            "7-Zip (7z.exe) was not found.\n"
            "The Disco Flight Assistant installer build requires 7-Zip to package "
            "the payload archive.\n\n"
            "Install 7-Zip from: https://www.7-zip.org\n"
            "Expected location: C:/Program Files/7-Zip/7z.exe\n"
            "Alternatively, add 7z.exe to your system PATH.\n"
            "After installing, re-run CMake configuration."
        )
    endif()

    message(STATUS "Found 7-Zip: ${SEVENZIP_EXECUTABLE}")
else()
    message(STATUS "DISCO_EMBED_PAYLOAD=OFF: Skipping payload embedding (development build)")
endif()

# ============================================================================
# wxWidgets Configuration - Use third_party/wxWidgets (populated by DownloadAndBuildWxWidgets.cmake)
# ============================================================================
set(wxWidgets_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/wxWidgets")
set(wxWidgets_LIB_DIR "${wxWidgets_ROOT_DIR}/lib/vc14x_x64_dll")

if(NOT EXISTS "${wxWidgets_ROOT_DIR}/include/wx/wx.h")
    message(FATAL_ERROR "Installer contract violation: wxWidgets headers not found at ${wxWidgets_ROOT_DIR}/include")
endif()

if(NOT EXISTS "${wxWidgets_LIB_DIR}")
    message(FATAL_ERROR "Installer contract violation: wxWidgets library dir not found at ${wxWidgets_LIB_DIR}")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz/miniz.h")
    message(FATAL_ERROR "Installer contract violation: miniz.h not found at ../external/miniz/miniz.h")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz/miniz.c")
    message(FATAL_ERROR "Installer contract violation: miniz.c not found at ../external/miniz/miniz.c")
endif()

# Find wxWidgets
find_package(wxWidgets REQUIRED COMPONENTS adv core base)

if(NOT wxWidgets_FOUND)
    message(FATAL_ERROR "wxWidgets not found in ${wxWidgets_ROOT_DIR}")
endif()

include(${wxWidgets_USE_FILE})

message(STATUS "Installer: wxWidgets found at ${wxWidgets_ROOT_DIR}")
message(STATUS "Installer: Using libraries from ${wxWidgets_LIB_DIR}")

# ============================================================================
# Shared source files (used by both installer and uninstaller)
# ============================================================================

set(SHARED_ENGINE_SOURCES
    installer/engine/SystemProbe.cpp
    installer/engine/RegistryManager.cpp
    installer/engine/FileOperations.cpp
    installer/engine/ShortcutManager.cpp
    installer/engine/FirewallManager.cpp
    installer/engine/DependencyChecker.cpp
    installer/engine/PayloadExtractor.cpp
    ../external/miniz/miniz.c
)

set(SHARED_ENGINE_HEADERS
    installer/engine/InstallerConfig.h
    installer/engine/SystemProbe.h
    installer/engine/RegistryManager.h
    installer/engine/FileOperations.h
    installer/engine/ShortcutManager.h
    installer/engine/FirewallManager.h
    installer/engine/DependencyChecker.h
    installer/engine/PayloadExtractor.h
)

set(SHARED_DCS_SOURCES
    installer/dcs/DCSDetector.cpp
    installer/dcs/ExportLuaEditor.cpp
    installer/dcs/DCSIntegration.cpp
)

set(SHARED_DCS_HEADERS
    installer/dcs/DCSDetector.h
    installer/dcs/ExportLuaEditor.h
    installer/dcs/DCSIntegration.h
)

set(SHARED_LOGGING_SOURCES
    installer/logging/InstallLogger.cpp
    installer/logging/RollbackManager.cpp
)

set(SHARED_LOGGING_HEADERS
    installer/logging/InstallLogger.h
    installer/logging/RollbackManager.h
)

set(DISCO_EXPORT_LUA_SOURCE
    ${CMAKE_SOURCE_DIR}/dcs_scripts/Disco/DiscoExport.lua)

if(NOT EXISTS ${DISCO_EXPORT_LUA_SOURCE})
    message(FATAL_ERROR "Installer contract violation: DiscoExport.lua not found at ${DISCO_EXPORT_LUA_SOURCE}")
endif()

# ============================================================================
# DiscoInstaller.exe
# ============================================================================

set(INSTALLER_SOURCES
    installer/InstallerApp.cpp
    installer/engine/InstallEngine.cpp
    installer/gui/InstallerWizard.cpp
    installer/gui/InstallerTheme.cpp
    installer/gui/pages/WelcomePage.cpp
    installer/gui/pages/LicensePage.cpp
    installer/gui/pages/InstallDirPage.cpp
    installer/gui/pages/DCSConfigPage.cpp
    installer/gui/pages/ComponentsPage.cpp
    installer/gui/pages/SummaryPage.cpp
    installer/gui/pages/ProgressPage.cpp
    installer/gui/pages/CompletionPage.cpp
    ${SHARED_ENGINE_SOURCES}
    ${SHARED_DCS_SOURCES}
    ${SHARED_LOGGING_SOURCES}
)

set(INSTALLER_HEADERS
    installer/InstallerApp.h
    installer/engine/InstallEngine.h
    installer/gui/InstallerWizard.h
    installer/gui/InstallerTheme.h
    installer/gui/pages/WelcomePage.h
    installer/gui/pages/LicensePage.h
    installer/gui/pages/InstallDirPage.h
    installer/gui/pages/DCSConfigPage.h
    installer/gui/pages/ComponentsPage.h
    installer/gui/pages/SummaryPage.h
    installer/gui/pages/ProgressPage.h
    installer/gui/pages/CompletionPage.h
    ${SHARED_ENGINE_HEADERS}
    ${SHARED_DCS_HEADERS}
    ${SHARED_LOGGING_HEADERS}
)

add_executable(DiscoInstaller WIN32
    ${INSTALLER_SOURCES}
    ${INSTALLER_HEADERS}
)

target_include_directories(DiscoInstaller PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/installer
    ${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz
)

target_link_libraries(DiscoInstaller PRIVATE
    ${wxWidgets_LIBRARIES}
    ws2_32          # Required for network operations (DCS integration)
    shell32         # Required for shortcuts (IShellLink)
    advapi32        # Required for registry operations
    ole32           # Required for COM (shortcuts, firewall)
    oleaut32        # Required for COM automation
    netapi32        # Required for firewall rules
)

# ============================================================================
# Copy wxWidgets runtime DLLs next to DiscoInstaller.exe
# The three DLLs (base, core, adv) are the only ones required at runtime for
# the installer's wizard UI. Generator expression selects debug (d suffix) or
# release variants automatically.
# ============================================================================
foreach(_wx_dll IN ITEMS
        "wxbase32u$<$<CONFIG:Debug>:d>_vc14x_x64.dll"
        "wxmsw32u$<$<CONFIG:Debug>:d>_core_vc14x_x64.dll"
        "wxmsw32u$<$<CONFIG:Debug>:d>_adv_vc14x_x64.dll")
    add_custom_command(TARGET DiscoInstaller POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${wxWidgets_LIB_DIR}/${_wx_dll}"
            "$<TARGET_FILE_DIR:DiscoInstaller>/${_wx_dll}"
        COMMENT "Copying ${_wx_dll} to bin/"
        VERBATIM
    )
endforeach()

if(DISCO_EMBED_PAYLOAD)
    # ========================================================================
    # STEP 1 — Create staging directory structure
    # Create a deterministic staging tree in the build directory. Each payload
    # category gets its own subfolder so later steps can copy and zip without
    # needing any external scripts.
    # ========================================================================
    add_custom_command(
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_dirs
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/bin
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/config
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/redist
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts
        COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_dirs
        COMMENT "Creating installer staging directories"
        VERBATIM
    )

    # ========================================================================
    # STEP 2 — Copy files into staging
    # Stage all install payload files using only cmake -E copy/copy_directory.
    # The stamp file makes CMake track the restaging boundary explicitly.
    # ========================================================================
    set(_DISCO_ARGUMENTS_LUA_SOURCE ${CMAKE_SOURCE_DIR}/dcs_scripts/Disco/DiscoArguments.lua)
    if(NOT EXISTS ${_DISCO_ARGUMENTS_LUA_SOURCE})
        message(FATAL_ERROR "Installer contract violation: DiscoArguments.lua not found at ${_DISCO_ARGUMENTS_LUA_SOURCE}")
    endif()

    set(_installer_stage_file_commands
        # Binaries are always sourced from DISCO_PAYLOAD_BIN_DIR (release build)
        # so that debug CRT DLLs are never included in the payload.
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/DiscoFlightAssistant.exe"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/DiscoFlightAssistant.exe"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/DiscoUninstaller.exe"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/DiscoUninstaller.exe"
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/installer/resources/app_icon.ico ${CMAKE_CURRENT_BINARY_DIR}/staging/bin/app_icon.ico
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/data ${CMAKE_CURRENT_BINARY_DIR}/staging/bin/data
        # disco_io.h — header-only interface for developers linking against disco_io
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_SOURCE_DIR}/disco-io/include/disco_io.h"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/disco_io.h"
        # DCS Lua scripts staged to dcs_scripts/ -- deployed by DCSIntegration at
        # install time to Saved Games\DCS\Scripts\Disco\ per selected DCS instance.
        COMMAND ${CMAKE_COMMAND} -E copy ${DISCO_EXPORT_LUA_SOURCE} ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/DiscoExport.lua
        COMMAND ${CMAKE_COMMAND} -E copy ${_DISCO_ARGUMENTS_LUA_SOURCE} ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/DiscoArguments.lua
        # Disco-IO: shim goes to dcs_scripts/DiscoIO/ (its own subdirectory)
        # and data JSON to dcs_scripts/DiscoIO_F-4E.json -- both deployed by
        # DCSIntegration at install time to Scripts\DiscoIO\.
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_SOURCE_DIR}/disco-io/lua/DiscoIOShim.lua"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/DiscoIOShim.lua"
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_SOURCE_DIR}/disco-io/data/F-4E.json"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/DiscoIO_F-4E.json"
        # Lua 5.4 compatible socket DLL + Lua wrapper (replaces DCS built-in for Lua 5.4 compatibility)
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_SOURCE_DIR}/external/luasocket/LunarModules/LuaSocket/3.0.0(Lua5.4)/socket/core.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/socket.dll"
        COMMAND ${CMAKE_COMMAND} -E copy
            "${CMAKE_SOURCE_DIR}/external/luasocket/LunarModules/LuaSocket/3.0.0(Lua5.4)/socket.lua"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts/socket.lua"
        # Copy TTS model (vits-piper with espeak-ng-data for phonemization)
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/voice_engine/models/tts"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/voice_engine/models/tts"
        # Copy ASR models (Zipformer + VAD)
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/voice_engine/models/asr"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/voice_engine/models/asr"
    )

    set(_installer_stage_file_depends
        ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_dirs
        # Depend on the release exe files directly so CMake re-stages when they
        # change (e.g. after a release build). Not CMake targets — they live in
        # a different build tree (DISCO_PAYLOAD_BIN_DIR).
        "${DISCO_PAYLOAD_BIN_DIR}/DiscoFlightAssistant.exe"
        "${DISCO_PAYLOAD_BIN_DIR}/DiscoUninstaller.exe"
        ${DISCO_EXPORT_LUA_SOURCE}
        ${_DISCO_ARGUMENTS_LUA_SOURCE}
        "${CMAKE_SOURCE_DIR}/disco-io/lua/DiscoIOShim.lua"
        "${CMAKE_SOURCE_DIR}/disco-io/data/F-4E.json"
        "${CMAKE_SOURCE_DIR}/external/luasocket/LunarModules/LuaSocket/3.0.0(Lua5.4)/socket/core.dll"
        ${CMAKE_CURRENT_SOURCE_DIR}/installer/resources/app_icon.ico
        # disco_io.h — header for developers linking against disco_io
        "${CMAKE_SOURCE_DIR}/disco-io/include/disco_io.h"
        # TTS model folder (vits-piper with espeak-ng-data)
        "${CMAKE_SOURCE_DIR}/voice_engine/models/tts/vits-piper-en_US-joe-medium"
        # ASR models folder (Zipformer + VAD)
        "${CMAKE_SOURCE_DIR}/voice_engine/models/asr"
    )

    # Copy runtime DLLs from DISCO_PAYLOAD_BIN_DIR (release build output).
    # All DLLs in the release bin/ are the correct release variants — they were
    # placed there by the release build's POST_BUILD copy steps.
    list(APPEND _installer_stage_file_commands
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/cargs.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/cargs.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/libespeak-ng.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/libespeak-ng.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/onnxruntime.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/onnxruntime.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/onnxruntime_providers_shared.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/onnxruntime_providers_shared.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/sherpa-onnx-c-api.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/sherpa-onnx-c-api.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/sherpa-onnx-cxx-api.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/sherpa-onnx-cxx-api.dll"
        # wxWidgets release DLLs -- sourced from DISCO_PAYLOAD_BIN_DIR where the
        # release build's POST_BUILD step already placed them.
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/wxbase32u_vc14x_x64.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/wxbase32u_vc14x_x64.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/wxmsw32u_core_vc14x_x64.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/wxmsw32u_core_vc14x_x64.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/wxmsw32u_adv_vc14x_x64.dll"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/wxmsw32u_adv_vc14x_x64.dll"
    )

    if(EXISTS ${CMAKE_SOURCE_DIR}/config)
        list(APPEND _installer_stage_file_commands
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/config ${CMAKE_CURRENT_BINARY_DIR}/staging/config
        )
        list(APPEND _installer_stage_file_depends ${CMAKE_SOURCE_DIR}/config)
    endif()

    if(NOT "${VCREDIST_PATH}" STREQUAL "")
        if(NOT EXISTS "${VCREDIST_PATH}")
            message(FATAL_ERROR
                "VCREDIST_PATH is set to '${VCREDIST_PATH}' but the file does not exist.\n"
                "Either correct the path or leave VCREDIST_PATH empty to omit VCRedist."
            )
        endif()
        list(APPEND _installer_stage_file_commands
            COMMAND ${CMAKE_COMMAND} -E copy ${VCREDIST_PATH} ${CMAKE_CURRENT_BINARY_DIR}/staging/redist/vc_redist.x64.exe
        )
        list(APPEND _installer_stage_file_depends ${VCREDIST_PATH})
    else()
        message(STATUS "VCREDIST_PATH not set: VCRedist will not be bundled in the installer.")
    endif()

    # Cleanup tool
    list(APPEND _installer_stage_file_commands
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${DISCO_PAYLOAD_BIN_DIR}/DiscoCleanupTool.exe"
            "${CMAKE_CURRENT_BINARY_DIR}/staging/bin/DiscoCleanupTool.exe"
    )
    list(APPEND _installer_stage_file_depends
        "${DISCO_PAYLOAD_BIN_DIR}/DiscoCleanupTool.exe"
    )

    add_custom_command(
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_files
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/bin
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/config
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/redist
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/bin
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/config
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/redist
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/staging/dcs_scripts
        ${_installer_stage_file_commands}
        # Remove development/VCS files that must not be shipped to end users.
        # copy_directory copies everything including .gitignore; delete them here.
        COMMAND ${CMAKE_COMMAND}
            -D "STAGING_DIR=${CMAKE_CURRENT_BINARY_DIR}/staging"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/RemoveUnwantedFiles.cmake"
        COMMAND ${CMAKE_COMMAND} -E touch ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_files
        DEPENDS ${_installer_stage_file_depends}
        COMMENT "Copying payload files to staging directory"
        VERBATIM
    )

    # ========================================================================
    # STEP 3 — Compress staging/ into payload.zip using 7-Zip
    # Use zip format specifically so the runtime extractor can read it with
    # miniz. The staging folder itself is not included in the archive root.
    # ========================================================================
    add_custom_command(
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/payload.zip
        COMMAND ${CMAKE_COMMAND} -E remove -f ${CMAKE_CURRENT_BINARY_DIR}/payload.zip
        COMMAND ${SEVENZIP_EXECUTABLE} a -tzip -mx=5 -mmt=on -bso0 -bsp0 -bse1 ${CMAKE_CURRENT_BINARY_DIR}/payload.zip ${CMAKE_CURRENT_BINARY_DIR}/staging/*
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_files
        COMMENT "Compressing payload into payload.zip"
        VERBATIM
    )

    # ========================================================================
    # STEP 4 — Compile installer.rc to installer.res
    # We compile the .rc file explicitly so payload.zip exists before rc.exe is
    # invoked. The .rc file is NOT added directly as a normal target source.
    # ========================================================================
    add_custom_command(
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/installer.res
        COMMAND ${CMAKE_RC_COMPILER}
            /nologo
            /I "${CMAKE_CURRENT_SOURCE_DIR}/installer"
            /I "${CMAKE_CURRENT_BINARY_DIR}"
            /fo "${CMAKE_CURRENT_BINARY_DIR}/installer.res"
            "${CMAKE_CURRENT_SOURCE_DIR}/installer/installer.rc"
        DEPENDS
            ${CMAKE_CURRENT_BINARY_DIR}/payload.zip
            ${CMAKE_CURRENT_SOURCE_DIR}/installer/installer.rc
            ${CMAKE_CURRENT_SOURCE_DIR}/installer/resource.h
        COMMENT "Compiling installer resources (embedding payload.zip)"
        VERBATIM
    )

    # ========================================================================
    # STEP 5 — Link installer.res into DiscoInstaller.exe
    # Represent resource compilation as its own target, then make the installer
    # depend on it and link the compiled .res as an input.
    # ========================================================================
add_custom_target(InstallerResources
    DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/staging/.stamp_files
)

add_dependencies(InstallerResources DiscoCleanupTool)

add_dependencies(DiscoInstaller InstallerResources)

    set_source_files_properties(
        ${CMAKE_CURRENT_BINARY_DIR}/installer.res
        PROPERTIES
            GENERATED TRUE
            EXTERNAL_OBJECT TRUE
    )

    target_sources(DiscoInstaller PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/installer.res
    )
else()
    message(STATUS
        "DISCO_EMBED_PAYLOAD=OFF: Building installer without embedded payload.\n"
        "The installer will not be distributable. For development use only."
    )
endif()

# Embed manifest for UAC elevation
if(MSVC)
    set_target_properties(DiscoInstaller PROPERTIES
        LINK_FLAGS "/MANIFESTUAC:\"level='requireAdministrator' uiAccess='false'\""
    )
endif()

# ============================================================================
# DiscoUninstaller.exe
# ============================================================================

set(UNINSTALLER_SOURCES
    uninstaller/UninstallerApp.cpp
    uninstaller/engine/UninstallEngine.cpp
    uninstaller/engine/InstallLogReader.cpp
    uninstaller/gui/UninstallDialog.cpp
    uninstaller/gui/UninstallProgressDlg.cpp
    ${SHARED_ENGINE_SOURCES}
    ${SHARED_DCS_SOURCES}
    ${SHARED_LOGGING_SOURCES}
)

set(UNINSTALLER_HEADERS
    uninstaller/UninstallerApp.h
    uninstaller/engine/UninstallEngine.h
    uninstaller/engine/InstallLogReader.h
    uninstaller/gui/UninstallDialog.h
    uninstaller/gui/UninstallProgressDlg.h
    ${SHARED_ENGINE_HEADERS}
    ${SHARED_DCS_HEADERS}
    ${SHARED_LOGGING_HEADERS}
)

# Resource file for uninstaller
set(UNINSTALLER_RESOURCES
    uninstaller/uninstaller.rc
)

add_executable(DiscoUninstaller WIN32
    ${UNINSTALLER_SOURCES}
    ${UNINSTALLER_HEADERS}
    ${UNINSTALLER_RESOURCES}
)

target_include_directories(DiscoUninstaller PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/installer
    ${CMAKE_CURRENT_SOURCE_DIR}/uninstaller
    ${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz
)

target_link_libraries(DiscoUninstaller PRIVATE
    ${wxWidgets_LIBRARIES}
    ws2_32
    shell32
    advapi32
    ole32
    oleaut32
    netapi32
)

# Copy wxWidgets runtime DLLs next to DiscoUninstaller.exe (same three as installer)
foreach(_wx_dll IN ITEMS
        "wxbase32u$<$<CONFIG:Debug>:d>_vc14x_x64.dll"
        "wxmsw32u$<$<CONFIG:Debug>:d>_core_vc14x_x64.dll"
        "wxmsw32u$<$<CONFIG:Debug>:d>_adv_vc14x_x64.dll")
    add_custom_command(TARGET DiscoUninstaller POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${wxWidgets_LIB_DIR}/${_wx_dll}"
            "$<TARGET_FILE_DIR:DiscoUninstaller>/${_wx_dll}"
        COMMENT "Copying ${_wx_dll} to bin/"
        VERBATIM
    )
endforeach()

# Embed manifest for UAC elevation
if(MSVC)
    set_target_properties(DiscoUninstaller PROPERTIES
        LINK_FLAGS "/MANIFESTUAC:\"level='requireAdministrator' uiAccess='false'\""
    )
endif()

# ============================================================================
# DiscoCleanupTool.exe - standalone directory removal utility
# ============================================================================

add_executable(DiscoCleanupTool WIN32
    uninstaller/cleanup_tool/CleanupTool.cpp
)

target_include_directories(DiscoCleanupTool PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/uninstaller
    ${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz
)

target_link_libraries(DiscoCleanupTool PRIVATE
    shell32
    shlwapi
)

# Copy to payload bin for staging (release build)
if(DISCO_EMBED_PAYLOAD AND DISCO_PAYLOAD_BIN_DIR)
    add_custom_command(TARGET DiscoCleanupTool POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:DiscoCleanupTool>
            "${DISCO_PAYLOAD_BIN_DIR}/DiscoCleanupTool.exe"
        COMMENT "Copying DiscoCleanupTool to payload bin"
    )
endif()

install(TARGETS DiscoCleanupTool
    RUNTIME DESTINATION bin
)

# ============================================================================
# Test harness (optional, console app for testing engine without GUI)
# ============================================================================
# ============================================================================

option(DISCO_BUILD_INSTALLER_TESTS "Build installer test harness" OFF)

if(DISCO_BUILD_INSTALLER_TESTS)
    add_executable(InstallerTests
        tests/test_engine.cpp
        ${SHARED_ENGINE_SOURCES}
        ${SHARED_DCS_SOURCES}
        ${SHARED_LOGGING_SOURCES}
        ${SHARED_ENGINE_HEADERS}
        ${SHARED_DCS_HEADERS}
        ${SHARED_LOGGING_HEADERS}
    )
    
    target_include_directories(InstallerTests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/installer
    )
    
    target_link_libraries(InstallerTests PRIVATE
        ws2_32
        shell32
        advapi32
        ole32
        oleaut32
        netapi32
    )
    
    # Console subsystem for tests
    if(MSVC)
        set_target_properties(InstallerTests PROPERTIES
            LINK_FLAGS "/SUBSYSTEM:CONSOLE"
        )
    endif()
endif()

# ============================================================================
# Installation rules
# ============================================================================

install(TARGETS DiscoInstaller DiscoUninstaller
    RUNTIME DESTINATION bin
)

add_custom_target(disco_installer_verify_contract
    COMMAND ${CMAKE_COMMAND} -E echo "Installer build contract verified"
    COMMAND ${CMAKE_COMMAND} -E echo "  - wxWidgets root: ${wxWidgets_ROOT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E echo "  - wxWidgets libs: ${wxWidgets_LIB_DIR}"
    COMMAND ${CMAKE_COMMAND} -E echo "  - miniz source: ${CMAKE_CURRENT_SOURCE_DIR}/../external/miniz/miniz.c"
    COMMENT "Verifying installer build contract")

add_dependencies(disco_installer_verify_contract DiscoInstaller DiscoUninstaller)
