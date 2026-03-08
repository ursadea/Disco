#include "DCSDetector.h"
#include "engine/RegistryManager.h"
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <knownfolders.h>
#include <algorithm>
#include <string>
#include <vector>

#pragma comment(lib, "shlwapi.lib")

// ============================================================================
// Detect
//
// Two-pronged detection (authoritative):
//   1. Standalone: HKCU\Software\Eagle Dynamics\{variant} -> "Path"
//   2. Steam: HKLM\SOFTWARE\WOW6432Node\Valve\Steam -> "InstallPath",
//             then find appmanifest_223750.acf across all Steam libraries.
//   3. Filesystem fallback as last resort.
// ============================================================================

void DCSDetector::Detect(InstallerConfig& config) {
    std::wstring savedGamesRoot = GetUserSavedGamesRoot();
    if (savedGamesRoot.empty()) {
        return;
    }

    // Deduplication helper: skip if we already have an entry for the same
    // Saved Games path (case-insensitive, normalises trailing slash differences).
    auto addIfUnique = [&config](const DCSInstance& instance) {
        for (const auto& existing : config.dcsInstances) {
            if (_wcsicmp(existing.savedGamesPath.c_str(),
                         instance.savedGamesPath.c_str()) == 0) {
                return;
            }
        }
        config.dcsInstances.push_back(instance);
    };

    // =========================================================================
    // 1. Standalone DCS (Stable and OpenBeta)
    //    Eagle Dynamics writes the install path to HKCU only.
    //    Key: HKEY_CURRENT_USER\Software\Eagle Dynamics\{variant}
    //    Value: "Path" (REG_SZ)
    // =========================================================================
    struct StandaloneProbe {
        const wchar_t* subKey;
        const wchar_t* friendlyName;
        const wchar_t* savedGamesSuffix;
    };

    static const StandaloneProbe standaloneProbes[] = {
        {
            L"SOFTWARE\\Eagle Dynamics\\DCS World",
            L"DCS World",
            L"DCS"
        },
        {
            L"SOFTWARE\\Eagle Dynamics\\DCS World OpenBeta",
            L"DCS World OpenBeta",
            L"DCS.openbeta"
        },
    };

    for (const auto& probe : standaloneProbes) {
        std::wstring installPath;
        if (RegistryManager::ReadString(HKEY_CURRENT_USER,
                probe.subKey, L"Path", installPath)
                && !installPath.empty()
                && PathFileExistsW(installPath.c_str())) {
            DCSInstance instance;
            if (ProbeDCSAtPath(installPath, savedGamesRoot,
                               probe.friendlyName, probe.savedGamesSuffix, instance)) {
                addIfUnique(instance);
            }
        }
    }

    // =========================================================================
    // 2. Steam DCS (AppID 223750 = DCS World Steam Edition)
    //
    //    Steam is a 32-bit application.  On 64-bit Windows it writes its own
    //    install path to HKLM\SOFTWARE\WOW6432Node\Valve\Steam -> InstallPath.
    //    (Our RegistryManager uses KEY_WOW64_64KEY, so we specify the full
    //    WOW6432Node path explicitly.)
    //
    //    To find the game:
    //      a. Check {steamPath}\steamapps\appmanifest_223750.acf (default lib)
    //      b. Parse {steamPath}\steamapps\libraryfolders.vdf for extra libs
    //         and repeat the manifest check in each one.
    //      c. Read "installdir" from the manifest to get the exact folder name.
    // =========================================================================
    std::wstring steamPath = FindSteamPath();
    if (!steamPath.empty()) {
        std::vector<std::wstring> libraries;
        libraries.push_back(steamPath);
        ParseSteamLibraries(steamPath, libraries);

        for (const auto& lib : libraries) {
            std::wstring manifestPath = lib + L"\\steamapps\\appmanifest_223750.acf";
            if (!PathFileExistsW(manifestPath.c_str())) {
                continue;
            }

            // Read the actual install-dir name from the manifest
            std::wstring installDir = ReadAcfInstallDir(manifestPath);
            if (installDir.empty()) {
                installDir = L"DCS World";  // Safe fallback
            }

            std::wstring dcsPath = lib + L"\\steamapps\\common\\" + installDir;
            if (PathFileExistsW(dcsPath.c_str())) {
                DCSInstance instance;
                if (ProbeDCSAtPath(dcsPath, savedGamesRoot,
                                   L"DCS World (Steam)", L"DCS", instance)) {
                    addIfUnique(instance);
                }
            }
        }
    }

    // =========================================================================
    // 3. Filesystem fallback — last resort only
    // =========================================================================
    static const wchar_t* fallbackPaths[] = {
        L"C:\\Program Files\\Eagle Dynamics\\DCS World",
        L"C:\\Program Files\\Eagle Dynamics\\DCS World OpenBeta",
        L"D:\\Program Files\\Eagle Dynamics\\DCS World",
        L"D:\\Program Files\\Eagle Dynamics\\DCS World OpenBeta",
        L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\DCS World",
        nullptr
    };

    for (int i = 0; fallbackPaths[i]; ++i) {
        if (!PathFileExistsW(fallbackPaths[i])) {
            continue;
        }
        std::wstring p(fallbackPaths[i]);
        bool isOpenBeta = p.find(L"OpenBeta") != std::wstring::npos;
        DCSInstance instance;
        if (ProbeDCSAtPath(p, savedGamesRoot,
                           isOpenBeta ? L"DCS World OpenBeta" : L"DCS World",
                           isOpenBeta ? L"DCS.openbeta" : L"DCS",
                           instance)) {
            addIfUnique(instance);
        }
    }

    std::sort(config.dcsInstances.begin(), config.dcsInstances.end(),
        [](const DCSInstance& a, const DCSInstance& b) {
            return a.name < b.name;
        });
}

// ============================================================================
// FindSteamPath
//
// Returns the Steam installation root (e.g. "C:\Program Files (x86)\Steam").
// Primary:  HKLM\SOFTWARE\WOW6432Node\Valve\Steam -> InstallPath
//           (Steam is 32-bit; on x64 Windows its HKLM key is in WOW6432Node)
// Fallback: HKCU\SOFTWARE\Valve\Steam -> SteamPath
//           (per-user Steam installations write here)
// ============================================================================

std::wstring DCSDetector::FindSteamPath() {
    std::wstring path;

    if (RegistryManager::ReadString(HKEY_LOCAL_MACHINE,
            L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath", path)
            && !path.empty()) {
        return path;
    }

    // Fallback for per-user Steam installations
    if (RegistryManager::ReadString(HKEY_CURRENT_USER,
            L"SOFTWARE\\Valve\\Steam", L"SteamPath", path)
            && !path.empty()) {
        // SteamPath uses forward slashes on some systems; normalise
        for (auto& ch : path) {
            if (ch == L'/') ch = L'\\';
        }
        return path;
    }

    return L"";
}

// ============================================================================
// ParseSteamLibraries
//
// Reads libraryfolders.vdf and appends every additional library root path
// to `libraries`.  Handles both old (indexed string) and new (nested object
// with "path" key) VDF formats.
// ============================================================================

void DCSDetector::ParseSteamLibraries(const std::wstring& steamPath,
                                       std::vector<std::wstring>& libraries) {
    std::wstring vdfPath = steamPath + L"\\steamapps\\libraryfolders.vdf";

    HANDLE hFile = CreateFileW(vdfPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return;
    }

    DWORD fileSize = GetFileSize(hFile, nullptr);
    if (fileSize == 0 || fileSize > 512 * 1024) {  // Sanity: ignore >512 KB
        CloseHandle(hFile);
        return;
    }

    std::string raw(fileSize, '\0');
    DWORD bytesRead = 0;
    ReadFile(hFile, raw.data(), fileSize, &bytesRead, nullptr);
    CloseHandle(hFile);
    raw.resize(bytesRead);

    // Parse every "path" key value pair in the VDF regardless of nesting level.
    // New format:  "path"    "D:\\SteamLibrary"
    // Old format:  "1"       "D:\\SteamLibrary"  (we skip old format — regex
    //              would be fragile; new format covers Steam 2021+)
    size_t pos = 0;
    while ((pos = raw.find("\"path\"", pos)) != std::string::npos) {
        pos += 6;  // skip past "path"
        // Skip whitespace/tabs between key and value
        while (pos < raw.size() && (raw[pos] == ' ' || raw[pos] == '\t'
                                    || raw[pos] == '\r' || raw[pos] == '\n')) {
            ++pos;
        }
        if (pos >= raw.size() || raw[pos] != '"') {
            continue;
        }
        ++pos;  // skip opening quote
        size_t end = raw.find('"', pos);
        if (end == std::string::npos) {
            break;
        }

        std::string pathUtf8 = raw.substr(pos, end - pos);

        // Unescape VDF double-backslashes
        std::string unescaped;
        unescaped.reserve(pathUtf8.size());
        for (size_t i = 0; i < pathUtf8.size(); ++i) {
            if (pathUtf8[i] == '\\' && i + 1 < pathUtf8.size()
                    && pathUtf8[i + 1] == '\\') {
                unescaped += '\\';
                ++i;
            } else {
                unescaped += pathUtf8[i];
            }
        }

        int wlen = MultiByteToWideChar(CP_UTF8, 0,
                unescaped.c_str(), -1, nullptr, 0);
        if (wlen > 1) {  // wlen includes null terminator
            std::wstring libPath(wlen - 1, L'\0');
            MultiByteToWideChar(CP_UTF8, 0,
                    unescaped.c_str(), -1, libPath.data(), wlen);
            if (!libPath.empty()) {
                libraries.push_back(libPath);
            }
        }

        pos = end + 1;
    }
}

// ============================================================================
// ReadAcfInstallDir
//
// Parses a Steam appmanifest_*.acf file (simple VDF key/value text) and
// returns the value of the "installdir" key, e.g. "DCS World".
// Returns empty string on failure.
// ============================================================================

std::wstring DCSDetector::ReadAcfInstallDir(const std::wstring& manifestPath) {
    HANDLE hFile = CreateFileW(manifestPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return L"";
    }

    DWORD fileSize = GetFileSize(hFile, nullptr);
    if (fileSize == 0 || fileSize > 256 * 1024) {
        CloseHandle(hFile);
        return L"";
    }

    std::string raw(fileSize, '\0');
    DWORD bytesRead = 0;
    ReadFile(hFile, raw.data(), fileSize, &bytesRead, nullptr);
    CloseHandle(hFile);
    raw.resize(bytesRead);

    // Find:  "installdir"  "DCS World"
    size_t pos = raw.find("\"installdir\"");
    if (pos == std::string::npos) {
        return L"";
    }
    pos += 12;  // skip past "installdir"

    // Skip whitespace
    while (pos < raw.size() && (raw[pos] == ' ' || raw[pos] == '\t'
                                 || raw[pos] == '\r' || raw[pos] == '\n')) {
        ++pos;
    }
    if (pos >= raw.size() || raw[pos] != '"') {
        return L"";
    }
    ++pos;  // skip opening quote

    size_t end = raw.find('"', pos);
    if (end == std::string::npos) {
        return L"";
    }

    std::string dirUtf8 = raw.substr(pos, end - pos);
    int wlen = MultiByteToWideChar(CP_UTF8, 0, dirUtf8.c_str(), -1, nullptr, 0);
    if (wlen <= 1) {
        return L"";
    }
    std::wstring result(wlen - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, dirUtf8.c_str(), -1, result.data(), wlen);
    return result;
}

std::wstring DCSDetector::GetUserSavedGamesRoot() {
    // Use SHGetKnownFolderPath for Saved Games folder
    PWSTR path = nullptr;
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &path);

    if (SUCCEEDED(hr) && path) {
        std::wstring result(path);
        CoTaskMemFree(path);
        return result;
    }

    // Fallback: %USERPROFILE%\Saved Games
    wchar_t profilePath[MAX_PATH];
    if (GetEnvironmentVariableW(L"USERPROFILE", profilePath, MAX_PATH) > 0) {
        return std::wstring(profilePath) + L"\\Saved Games";
    }

    return L"";
}

bool DCSDetector::ProbeDCSAtPath(const std::wstring& installPath,
                                  const std::wstring& savedGamesRoot,
                                  const wchar_t* friendlyName,
                                  const wchar_t* savedGamesSuffix,
                                  DCSInstance& outInstance) {
    // Verify the install path looks like a valid DCS installation
    // Check for DCS.exe or DCS_updater.exe
    std::wstring dcsExe = installPath + L"\\bin\\DCS.exe";
    std::wstring updaterExe = installPath + L"\\DCS_updater.exe";

    if (!PathFileExistsW(dcsExe.c_str()) && !PathFileExistsW(updaterExe.c_str())) {
        return false;
    }

    // Construct Saved Games path
    std::wstring savedGamesPath = savedGamesRoot + L"\\" + savedGamesSuffix;

    // Saved Games folder might not exist yet (fresh DCS install)
    // That's okay - we can still detect it

    // Check if we have write permission to Saved Games (or its parent if it doesn't exist)
    std::wstring pathToCheck = PathFileExistsW(savedGamesPath.c_str()) 
                                ? savedGamesPath 
                                : savedGamesRoot;

    if (!HasWritePermission(pathToCheck)) {
        // Can't integrate without write access
        return false;
    }

    // Fill in the instance data
    outInstance.name = friendlyName;
    outInstance.installPath = installPath;
    outInstance.savedGamesPath = savedGamesPath;
    outInstance.selected = false; // User will select in GUI

    return true;
}

bool DCSDetector::HasWritePermission(const std::wstring& path) {
    // Try to create a temp file in the directory
    std::wstring testFile = path + L"\\.disco_write_test";

    HANDLE h = CreateFileW(
        testFile.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
        nullptr);

    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }

    CloseHandle(h); // File is automatically deleted due to FILE_FLAG_DELETE_ON_CLOSE
    return true;
}
