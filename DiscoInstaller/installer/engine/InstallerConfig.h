#pragma once

#include <string>
#include <vector>
#include <cstdint>

// ============================================================================
// Shared data structures used throughout the installer and uninstaller
// ============================================================================

struct DCSInstance {
    std::wstring name;           // "DCS World" or "DCS World OpenBeta"
    std::wstring installPath;    // Path to DCS installation directory
    std::wstring savedGamesPath; // Path to Saved Games\DCS or DCS.openbeta
    bool         selected;       // User chose to integrate with this instance

    DCSInstance() : selected(false) {}
};

struct ComponentSelection {
    bool coreApp       = true;   // Always true, required
    bool voiceEngine   = true;   // Always true, required
    bool documentation = true;
    bool devTools      = false;
};

struct ShortcutOptions {
    bool desktopShortcut   = true;
    bool startMenuFolder   = true;
    bool quickLaunch       = false;
};

struct InstallerConfig {
    // Populated by SystemProbe
    std::wstring  detectedOSVersion;
    bool          isAdmin            = false;
    bool          isX64              = false;
    uint64_t      availableDiskBytes = 0;
    uint64_t      requiredDiskBytes  = 650 * 1024 * 1024;  // ~650 MB default

    // Populated by existing installation detection
    bool          existingInstallFound  = false;
    std::wstring  existingInstallPath;
    std::wstring  existingInstallVersion;
    bool          isUpgrade             = false;

    // User selections
    std::wstring  installPath = L"C:\\Program Files\\Disco Flight Assistant";
    ComponentSelection components;
    ShortcutOptions    shortcuts;
    std::vector<DCSInstance> dcsInstances;  // All detected; user marks selected=true

    // Set by InstallEngine::RunFileInstallation after payload extraction.
    // Used by DCSIntegration to locate the dcs_scripts/ directory inside the
    // extracted payload when deploying Lua files to Saved Games.
    std::wstring  payloadRoot;

    // Install state
    bool          installationComplete = false;
    bool          rollbackPerformed    = false;

    // Post-install action selected by the user on the completion page
    bool          launchApplication    = true;
};
