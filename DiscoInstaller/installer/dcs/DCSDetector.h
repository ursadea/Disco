#pragma once

#include "engine/InstallerConfig.h"
#include <string>
#include <vector>

// ============================================================================
// DCSDetector - Finds DCS installations and Saved Games paths
//
// Detection strategy (authoritative):
//   1. Standalone (Stable/OpenBeta): HKCU\SOFTWARE\Eagle Dynamics\{variant} -> Path
//   2. Steam: HKLM\SOFTWARE\WOW6432Node\Valve\Steam -> InstallPath,
//             then locate appmanifest_223750.acf across all Steam libraries
//   3. Filesystem fallback: well-known paths as last resort
// ============================================================================

class DCSDetector {
public:
    static void Detect(InstallerConfig& config);

private:
    static std::wstring GetUserSavedGamesRoot();

    // Returns the Steam installation path, or empty string if not found
    static std::wstring FindSteamPath();

    // Populates `libraries` with all Steam library root paths from libraryfolders.vdf
    static void ParseSteamLibraries(const std::wstring& steamPath,
                                    std::vector<std::wstring>& libraries);

    // Reads the "installdir" field from a Steam appmanifest_*.acf file
    static std::wstring ReadAcfInstallDir(const std::wstring& manifestPath);

    static bool ProbeDCSAtPath(const std::wstring& installPath,
                                const std::wstring& savedGamesRoot,
                                const wchar_t* friendlyName,
                                const wchar_t* savedGamesSuffix,
                                DCSInstance& outInstance);

    static bool HasWritePermission(const std::wstring& path);
};
