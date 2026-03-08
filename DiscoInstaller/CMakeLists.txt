cmake_minimum_required(VERSION 3.20)

project(DiscoInstaller VERSION 1.0.0 LANGUAGES C CXX)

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
# wxWidgets Configuration - Use third_party directory (which IS wxWidgets)
# ============================================================================
# The third_party directory is the wxWidgets source tree itself
set(wxWidgets_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party")
set(wxWidgets_LIB_DIR "${wxWidgets_ROOT_DIR}/lib/vc_x64_lib")

if(NOT EXISTS "${wxWidgets_ROOT_DIR}/include/wx/version.h")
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

# Resource file for installer
set(INSTALLER_RESOURCES
    installer/installer.rc
)

add_executable(DiscoInstaller WIN32
    ${INSTALLER_SOURCES}
    ${INSTALLER_HEADERS}
    ${INSTALLER_RESOURCES}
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

# Embed manifest for UAC elevation
if(MSVC)
    set_target_properties(DiscoUninstaller PROPERTIES
        LINK_FLAGS "/MANIFESTUAC:\"level='requireAdministrator' uiAccess='false'\""
    )
endif()

# ============================================================================
# Test harness (optional, console app for testing engine without GUI)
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
