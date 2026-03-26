#include "UninstallEngine.h"
#include "../../installer/logging/InstallLogger.h"
#include "../../installer/dcs/ExportLuaEditor.h"
#include "../../installer/engine/RegistryManager.h"
#include "../../installer/engine/ShortcutManager.h"
#include "../../installer/engine/FirewallManager.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

UninstallEngine::UninstallEngine(UninstallMode mode, InstallLogger& logger)
    : m_mode(mode), m_logger(logger) {
}

bool UninstallEngine::LoadInstallLog(const std::wstring& logPath) {
    if (!PathFileExistsW(logPath.c_str())) {
        m_logger.LogError(L"Install log not found: " + logPath);
        return false;
    }

    InstallLogger::InstallRecord record = InstallLogger::ReadLogFile(logPath);

    if (record.installDir.empty() && record.installedFiles.empty()) {
        m_logger.LogError(L"Install log is empty or could not be parsed: " + logPath);
        return false;
    }

    m_installDir               = record.installDir;
    m_installedFiles           = record.installedFiles;
    m_modifiedExportLuaPaths   = record.exportLuaPaths;
    m_shortcuts                = record.shortcutPaths;
    m_firewallRule             = record.firewallRuleName;

    // Build registry key list from the log (stored as full key paths)
    m_registryKeys             = record.registryKeys;

    m_logger.Log(L"Install log loaded: " + logPath);
    m_logger.Log(L"  Install dir   : " + m_installDir);
    m_logger.Log(L"  Files         : " + std::to_wstring(m_installedFiles.size()));
    m_logger.Log(L"  Export.lua(s) : " + std::to_wstring(m_modifiedExportLuaPaths.size()));
    m_logger.Log(L"  Shortcuts     : " + std::to_wstring(m_shortcuts.size()));
    return true;
}

bool UninstallEngine::CopySelfToTemp(std::wstring& outTempExePath) {
    wchar_t selfPathBuf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, selfPathBuf, MAX_PATH);
    std::wstring selfPath = selfPathBuf;

    // Extract the directory the uninstaller is running from — this is where
    // the wx DLLs live.  We must copy them alongside the temp copy so the
    // child process can load them.
    std::wstring selfDir = selfPath;
    size_t lastSlash = selfDir.find_last_of(L'\\');
    if (lastSlash != std::wstring::npos)
        selfDir = selfDir.substr(0, lastSlash + 1);

    // Create a unique temp subdirectory so we don't collide with other runs
    wchar_t tempRoot[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempRoot);
    std::wstring tempDir = std::wstring(tempRoot) + L"DiscoUninstall_"
                           + std::to_wstring(GetTickCount64());
    if (!CreateDirectoryW(tempDir.c_str(), nullptr)) {
        m_logger.LogError(L"CopySelfToTemp: CreateDirectoryW failed for " + tempDir
                          + L" (error " + std::to_wstring(GetLastError()) + L")");
        return false;
    }

    // Copy the uninstaller exe
    std::wstring tempExe = tempDir + L"\\DiscoUninstaller.exe";
    if (!CopyFileW(selfPath.c_str(), tempExe.c_str(), FALSE)) {
        m_logger.LogError(L"CopySelfToTemp: CopyFileW failed for exe (error "
                          + std::to_wstring(GetLastError()) + L")");
        return false;
    }

    // Copy every DLL next to the exe so the Windows loader can resolve them.
    // wxWidgets DLLs (wxbase32u*, wxmsw32u*) are required; copy all DLLs to
    // be safe against future dependency changes.
    std::wstring dllPattern = selfDir + L"*.dll";
    WIN32_FIND_DATAW ffd = {};
    HANDLE hFind = FindFirstFileW(dllPattern.c_str(), &ffd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            std::wstring srcDll = selfDir + ffd.cFileName;
            std::wstring dstDll = tempDir + L"\\" + ffd.cFileName;
            if (!CopyFileW(srcDll.c_str(), dstDll.c_str(), FALSE)) {
                m_logger.Log(L"CopySelfToTemp: warning — could not copy DLL: "
                             + std::wstring(ffd.cFileName));
            }
        } while (FindNextFileW(hFind, &ffd));
        FindClose(hFind);
    }

    outTempExePath = tempExe;
    m_logger.Log(L"Copied uninstaller + DLLs to temp: " + tempDir);
    return true;
}

bool UninstallEngine::LaunchFinalCleanup(DWORD parentPid,
                                          const std::wstring& tempExePath,
                                          const std::wstring& installDir) {
    // Build parameter string: /FINALCLEANUP <pid> "<installDir>"
    std::wstring params = L"/FINALCLEANUP " + std::to_wstring(parentPid)
                          + L" \"" + installDir + L"\"";

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize       = sizeof(sei);
    sei.fMask        = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb       = L"open";  // inherit current elevation; no second UAC prompt
    sei.lpFile       = tempExePath.c_str();
    sei.lpParameters = params.c_str();
    sei.nShow        = SW_HIDE;

    if (!ShellExecuteExW(&sei)) {
        m_logger.LogError(L"LaunchFinalCleanup: ShellExecuteExW failed (error "
                          + std::to_wstring(GetLastError()) + L")");
        return false;
    }

    if (sei.hProcess) CloseHandle(sei.hProcess);
    m_logger.Log(L"Final cleanup process launched: " + tempExePath);
    m_logger.Log(L"Install directory will be removed after this process exits: " + installDir);
    return true;
}

bool UninstallEngine::RemoveDCSIntegration() {
    if (m_progressCb) m_progressCb(10, L"Removing DCS integration...");

    if (m_modifiedExportLuaPaths.empty()) {
        m_logger.Log(L"No Export.lua paths recorded — skipping DCS integration removal");
        return true;
    }

    bool allOk = true;
    ExportLuaEditor editor(m_logger);
    for (const auto& path : m_modifiedExportLuaPaths) {
        m_logger.Log(L"Removing Disco section from: " + path);
        if (!editor.Remove(path)) {
            m_logger.LogError(L"Failed to remove Disco section from: " + path);
            allOk = false;
        }

        // Extract parent directory from the Export.lua path
        std::wstring dir = path;
        size_t lastSlash = dir.find_last_of(L'\\');
        if (lastSlash != std::wstring::npos)
            dir = dir.substr(0, lastSlash);

        // Delete any backup files created during install (Export.lua.bak.YYYYMMDD_HHMMSS).
        // Leaving them behind can corrupt a future install/uninstall cycle.
        std::wstring pattern = path + L".bak.*";
        WIN32_FIND_DATAW ffd = {};
        HANDLE hFind = FindFirstFileW(pattern.c_str(), &ffd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                std::wstring backupPath = dir + L"\\" + ffd.cFileName;
                if (DeleteFileW(backupPath.c_str()))
                    m_logger.Log(L"Deleted Export.lua backup: " + backupPath);
                else
                    m_logger.LogError(L"Failed to delete Export.lua backup: " + backupPath
                                      + L" (error " + std::to_wstring(GetLastError()) + L")");
            } while (FindNextFileW(hFind, &ffd));
            FindClose(hFind);
        }

        // Delete the Scripts\Disco directory (contains DiscoExport.lua, DiscoArguments.lua)
        std::wstring discoDir = dir + L"\\Disco";
        if (PathFileExistsW(discoDir.c_str())) {
            std::wstring from = discoDir + L'\0';
            SHFILEOPSTRUCTW op = {};
            op.wFunc  = FO_DELETE;
            op.pFrom  = from.c_str();
            op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
            if (SHFileOperationW(&op) == 0)
                m_logger.Log(L"Removed DCS scripts directory: " + discoDir);
            else
                m_logger.LogError(L"Failed to remove DCS scripts directory: " + discoDir);
        }
    }
    return allOk;
}


bool UninstallEngine::RemoveFiles() {
    if (m_progressCb) m_progressCb(30, L"Removing installed files...");

    bool allOk = true;

    // Delete all tracked installed files.
    // In Complete mode the running uninstaller exe is locked by Windows and cannot
    // be deleted here — that is expected.  LaunchFinalCleanup() removes the
    // remaining directory contents after this process has fully exited.
    for (const auto& filePath : m_installedFiles) {
        if (!PathFileExistsW(filePath.c_str())) continue;
        if (!DeleteFileW(filePath.c_str())) {
            DWORD err = GetLastError();
            if (err == ERROR_SHARING_VIOLATION || err == ERROR_ACCESS_DENIED) {
                m_logger.Log(L"Skipping locked file (will be removed by final cleanup): " + filePath);
            } else if (!MoveFileExW(filePath.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT)) {
                m_logger.LogError(L"Failed to delete file: " + filePath);
                allOk = false;
            } else {
                m_logger.Log(L"Scheduled for reboot deletion: " + filePath);
            }
        } else {
            m_logger.Log(L"Deleted: " + filePath);
        }
    }

// For KeepUserData mode, also attempt to remove the install directory itself.
// (Complete mode relies on LaunchFinalCleanup to handle the directory.)
if (m_mode == UninstallMode::KeepUserData &&
    !m_installDir.empty() && PathFileExistsW(m_installDir.c_str())) {
    std::wstring from = m_installDir + L'\0';
    SHFILEOPSTRUCTW op = {};
    op.wFunc  = FO_DELETE;
    op.pFrom  = from.c_str();
    op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
    int shResult = SHFileOperationW(&op);
    if (shResult != 0) {
        m_logger.LogError(L"SHFileOperation failed to remove install dir (code "
                          + std::to_wstring(shResult) + L"): " + m_installDir);
        allOk = false;
    } else {
        m_logger.Log(L"Removed install directory: " + m_installDir);
    }
}

    return allOk;
}

bool UninstallEngine::RemoveShortcuts() {
    if (m_progressCb) m_progressCb(50, L"Removing shortcuts...");

    bool allOk = true;
    for (const auto& lnk : m_shortcuts) {
        if (!ShortcutManager::DeleteShortcut(lnk)) {
            m_logger.LogError(L"Failed to delete shortcut: " + lnk);
            allOk = false;
        } else {
            m_logger.Log(L"Deleted shortcut: " + lnk);
        }
    }

    // Remove the Start Menu folder if it is now empty
    PWSTR startMenuPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &startMenuPath))) {
        std::wstring folder = std::wstring(startMenuPath) + L"\\Disco Flight Assistant";
        CoTaskMemFree(startMenuPath);
        RemoveDirectoryW(folder.c_str()); // no-op if not empty
    }

    return allOk;
}

bool UninstallEngine::RemoveFirewallRules() {
    if (m_progressCb) m_progressCb(65, L"Removing firewall rules...");

    if (m_firewallRule.empty()) {
        m_logger.Log(L"No firewall rule recorded — skipping");
        return true;
    }

    if (FirewallManager::RemoveRule(m_firewallRule)) {
        m_logger.Log(L"Removed firewall rule: " + m_firewallRule);
        return true;
    }

    m_logger.LogError(L"Failed to remove firewall rule: " + m_firewallRule);
    return false;
}

bool UninstallEngine::RemoveRegistry() {
    if (m_progressCb) m_progressCb(80, L"Removing registry entries...");

    bool allOk = true;

    // Delete the dedicated application key written by the installer for log discovery
    const std::wstring appKey = L"SOFTWARE\\Disco Flight Assistant";
    LSTATUS appStatus = RegDeleteKeyExW(HKEY_LOCAL_MACHINE, appKey.c_str(),
                                        KEY_WOW64_64KEY, 0);
    if (appStatus == ERROR_SUCCESS || appStatus == ERROR_FILE_NOT_FOUND) {
        m_logger.Log(L"Removed application registry key");
    } else {
        m_logger.LogError(L"Failed to remove application registry key: HKLM\\" + appKey
                          + L" (error " + std::to_wstring(appStatus) + L")");
        allOk = false;
    }

    // Delete the standard Windows uninstall key
    const std::wstring uninstallKey =
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Disco Flight Assistant";
    LSTATUS status = RegDeleteKeyExW(HKEY_LOCAL_MACHINE, uninstallKey.c_str(),
                                     KEY_WOW64_64KEY, 0);
    if (status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND) {
        m_logger.Log(L"Removed uninstall registry key");
    } else {
        m_logger.LogError(L"Failed to remove registry key: HKLM\\" + uninstallKey
                          + L" (error " + std::to_wstring(status) + L")");
        allOk = false;
    }

    return allOk;
}

bool UninstallEngine::Verify() {
    if (m_progressCb) m_progressCb(95, L"Verifying removal...");

    bool clean = true;

    // In Complete mode the install directory is removed by the final cleanup process
    // after this process exits — it will still exist here, so skip that check.
    if (m_mode != UninstallMode::Complete) {
        if (!m_installDir.empty() && PathFileExistsW(m_installDir.c_str())) {
            m_logger.LogError(L"Install directory still present after uninstall: " + m_installDir);
            clean = false;
        }
    }

    // Check uninstall registry key is gone
    const std::wstring uninstallKey =
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Disco Flight Assistant";
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, uninstallKey.c_str(), 0,
                      KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        m_logger.LogError(L"Uninstall registry key still present after uninstall");
        clean = false;
    }

    if (clean) m_logger.Log(L"Verification passed — uninstall complete");
    return clean;
}

void UninstallEngine::SetProgressCallback(ProgressCallback cb) {
    m_progressCb = cb;
}

void UninstallEngine::RequestCancel() {
    m_cancelRequested = true;
}

