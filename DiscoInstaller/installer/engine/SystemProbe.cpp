#include "SystemProbe.h"
#include "RegistryManager.h"
#include "dcs/DCSDetector.h"
#include <windows.h>
#include <winternl.h>
#include <shlwapi.h>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "shlwapi.lib")

// RtlGetVersion function pointer type
typedef NTSTATUS(WINAPI* RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

bool SystemProbe::Probe(InstallerConfig& config) {
    // Run all checks in sequence
    // If any critical check fails, return false

    if (!CheckWindowsVersion(config)) {
        return false;
    }

    if (!CheckAdminPrivileges(config)) {
        return false;
    }

    if (!CheckArchitecture(config)) {
        return false;
    }

    // Extract drive letter from install path for disk space check
    // H-1 fix: guard against empty or short installPath
    std::wstring targetDrive;
    if (config.installPath.length() >= 3) {
        targetDrive = config.installPath.substr(0, 3); // "C:\"
    } else {
        targetDrive = L"C:\\"; // Default to C: if path is empty/invalid
    }
    if (!CheckDiskSpace(config, targetDrive)) {
        // Low disk space is a warning, not a fatal error
        // User can choose a different path
    }

    // Detect existing installation (not fatal if not found)
    DetectExistingInstallation(config);

    // Detect DCS installations (not fatal if not found)
    DetectDCSInstallations(config);

    // Check for conflicts
    CheckConflicts(config);

    return true;
}

bool SystemProbe::CheckWindowsVersion(InstallerConfig& config) {
    // Use RtlGetVersion to bypass VerifyVersionInfo compatibility shim
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) {
        config.detectedOSVersion = L"Unknown";
        return false;
    }

    RtlGetVersionPtr RtlGetVersion = 
        reinterpret_cast<RtlGetVersionPtr>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (!RtlGetVersion) {
        config.detectedOSVersion = L"Unknown";
        return false;
    }

    RTL_OSVERSIONINFOW osvi = {};
    osvi.dwOSVersionInfoSize = sizeof(osvi);

    NTSTATUS status = RtlGetVersion(&osvi);
    if (status != 0) { // STATUS_SUCCESS is 0
        config.detectedOSVersion = L"Unknown";
        return false;
    }

    // Require Windows 10 or later (major version 10)
    if (osvi.dwMajorVersion < 10) {
        std::wstringstream ss;
        ss << L"Windows " << osvi.dwMajorVersion << L"." << osvi.dwMinorVersion 
           << L" (Build " << osvi.dwBuildNumber << L") - Unsupported";
        config.detectedOSVersion = ss.str();
        return false;
    }

    // Build human-readable version string
    std::wstringstream ss;
    if (osvi.dwMajorVersion == 10 && osvi.dwBuildNumber >= 22000) {
        ss << L"Windows 11";
    } else if (osvi.dwMajorVersion == 10) {
        ss << L"Windows 10";
    } else {
        ss << L"Windows " << osvi.dwMajorVersion << L"." << osvi.dwMinorVersion;
    }
    ss << L" (Build " << osvi.dwBuildNumber << L")";

    config.detectedOSVersion = ss.str();
    return true;
}

bool SystemProbe::CheckAdminPrivileges(InstallerConfig& config) {
    // Check if the current process has administrator privileges
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;

    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;

    // Create SID for BUILTIN\Administrators group
    if (!AllocateAndInitializeSid(
        &ntAuthority,
        2,
        SECURITY_BUILTIN_DOMAIN_RID,
        DOMAIN_ALIAS_RID_ADMINS,
        0, 0, 0, 0, 0, 0,
        &adminGroup)) {
        config.isAdmin = false;
        return false;
    }

    // Check if the current token is a member of the Administrators group
    if (!CheckTokenMembership(nullptr, adminGroup, &isAdmin)) {
        FreeSid(adminGroup);
        config.isAdmin = false;
        return false;
    }

    FreeSid(adminGroup);
    config.isAdmin = (isAdmin == TRUE);

    // If not admin, the manifest should have triggered UAC elevation
    // This is a belt-and-suspenders check
    return config.isAdmin;
}

bool SystemProbe::CheckArchitecture(InstallerConfig& config) {
    // Check if running on x64 architecture
    SYSTEM_INFO si;
    GetNativeSystemInfo(&si);

    config.isX64 = (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64);

    // Disco Flight Assistant requires x64
    return config.isX64;
}

bool SystemProbe::CheckDiskSpace(InstallerConfig& config, const std::wstring& targetDrive) {
    // Ensure drive path ends with backslash
    std::wstring drivePath = targetDrive;
    if (drivePath.back() != L'\\') {
        drivePath += L'\\';
    }

    ULARGE_INTEGER freeBytesAvailable;
    ULARGE_INTEGER totalBytes;
    ULARGE_INTEGER totalFreeBytes;

    if (!GetDiskFreeSpaceExW(
        drivePath.c_str(),
        &freeBytesAvailable,
        &totalBytes,
        &totalFreeBytes)) {
        // If we can't get disk space, assume it's available
        config.availableDiskBytes = config.requiredDiskBytes;
        return true;
    }

    config.availableDiskBytes = freeBytesAvailable.QuadPart;

    // Return true if we have enough space
    return config.availableDiskBytes >= config.requiredDiskBytes;
}

bool SystemProbe::DetectExistingInstallation(InstallerConfig& config) {
    // Read from the standard Windows uninstall registry key
    const std::wstring uninstallKey =
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Disco Flight Assistant";

    std::wstring installPath;
    std::wstring version;

    bool hasInstallPath = RegistryManager::ReadString(
        HKEY_LOCAL_MACHINE, uninstallKey, L"InstallPath", installPath);

    bool hasVersion = RegistryManager::ReadString(
        HKEY_LOCAL_MACHINE, uninstallKey, L"Version", version);

    // Remove stale legacy key written by earlier builds (wrong path)
    const std::wstring legacyKey = L"SOFTWARE\\Disco Flight Assistant";
    if (RegistryManager::KeyExists(HKEY_LOCAL_MACHINE, legacyKey)) {
        RegistryManager::DeleteKey(HKEY_LOCAL_MACHINE, legacyKey);
    }

    if (hasInstallPath && !installPath.empty()) {
        // Validate the exe actually exists; a registry entry without files is stale
        std::wstring mainExe = installPath + L"\\bin\\DiscoFlightAssistant.exe";
        if (!PathFileExistsW(mainExe.c_str())) {
            // Stale registry entry — treat as fresh install, clean up the key
            RegistryManager::DeleteKey(HKEY_LOCAL_MACHINE, uninstallKey);
            config.existingInstallFound = false;
            config.isUpgrade = false;
            return false;
        }

        config.existingInstallFound = true;
        config.existingInstallPath = installPath;
        config.existingInstallVersion = hasVersion ? version : L"Unknown";
        config.isUpgrade = true;
        return true;
    }

    config.existingInstallFound = false;
    config.isUpgrade = false;
    return false;
}

void SystemProbe::DetectDCSInstallations(InstallerConfig& config) {
    // Delegate to DCSDetector class
    DCSDetector::Detect(config);
}

void SystemProbe::CheckConflicts(InstallerConfig& config) {
    // Check for potential conflicts

    // 1. If installing to a path inside a DCS directory, warn (but don't block)
    for (const auto& dcs : config.dcsInstances) {
        if (config.installPath.find(dcs.installPath) == 0 ||
            config.installPath.find(dcs.savedGamesPath) == 0) {
            // Installing inside DCS directory - this is a potential issue
            // The GUI should show a warning but allow override
            // For now, we just note it in the config
            // This will be checked by InstallDirPage validation
        }
    }

    // 2. Check if another voice assistant is installed (future enhancement)
    // Could check for SRS, Viacom, etc. registry keys

    // 3. Check for required dependencies (future enhancement)
    // VCRedist, .NET Framework, etc.
}
