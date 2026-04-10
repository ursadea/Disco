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
#include <set>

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

bool UninstallEngine::PrepareCleanupTool(DWORD parentPid) {
    if (m_installDir.empty()) {
        m_logger.LogError(L"Cannot prepare cleanup tool: install directory not set");
        return false;
    }

    std::wstring cleanupToolPath = m_installDir + L"\\bin\\DiscoCleanupTool.exe";
    if (!PathFileExistsW(cleanupToolPath.c_str())) {
        m_logger.LogError(L"Cleanup tool not found: " + cleanupToolPath);
        return false;
    }

    wchar_t tempPathBuf[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempPathBuf);
    m_cleanupToolTempPath = std::wstring(tempPathBuf) + L"DiscoCleanupTool.exe";

    if (!CopyFileW(cleanupToolPath.c_str(), m_cleanupToolTempPath.c_str(), FALSE)) {
        DWORD err = GetLastError();
        m_logger.LogError(L"Failed to copy cleanup tool to temp (error " + std::to_wstring(err) + L"): " + cleanupToolPath + L" -> " + m_cleanupToolTempPath);
        m_cleanupToolTempPath.clear();
        return false;
    }
    m_logger.Log(L"Copied cleanup tool to temp: " + m_cleanupToolTempPath);

    m_cleanupParams = L"/CLEANUP " + std::to_wstring(parentPid) + L" \"" + m_installDir + L"\"";

    return true;
}

bool UninstallEngine::LaunchCleanupTool() {
    if (m_cleanupToolTempPath.empty()) {
        m_logger.LogError(L"Cannot launch cleanup tool: not prepared");
        return false;
    }

    SHELLEXECUTEINFOW sei = {};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = L"open";
    sei.lpFile = m_cleanupToolTempPath.c_str();
    sei.lpParameters = m_cleanupParams.c_str();
    sei.nShow = SW_HIDE;

    if (!ShellExecuteExW(&sei)) {
        DWORD err = GetLastError();
        m_logger.LogError(L"Failed to launch cleanup tool (error " + std::to_wstring(err) + L"): " + m_cleanupToolTempPath);
        return false;
    }

    if (sei.hProcess) CloseHandle(sei.hProcess);
    m_logger.Log(L"Launched cleanup tool: " + m_cleanupToolTempPath);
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
    std::set<std::wstring> discoDirsToDelete;

    for (const auto& path : m_modifiedExportLuaPaths) {
        m_logger.Log(L"Removing Disco section from: " + path);
        if (!editor.Remove(path)) {
            m_logger.LogError(L"Failed to remove Disco section from: " + path);
            allOk = false;
        }

        // Delete any backup files created during install (Export.lua.bak.YYYYMMDD_HHMMSS).
        // Leaving them behind can corrupt a future install/uninstall cycle.
        std::wstring pattern = path + L".bak.*";
        WIN32_FIND_DATAW ffd = {};
        HANDLE hFind = FindFirstFileW(pattern.c_str(), &ffd);
        if (hFind != INVALID_HANDLE_VALUE) {
            // Extract directory from the Export.lua path
            std::wstring dir = path;
            size_t lastSlash = dir.find_last_of(L'\\');
            if (lastSlash != std::wstring::npos)
                dir = dir.substr(0, lastSlash);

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

        // Determine the Scripts\Disco directory associated with this Export.lua.
        // Export.lua lives in ".../Saved Games/DCS/Scripts/Export.lua"
        // We created ".../Saved Games/DCS/Scripts/Disco/" during install.
        std::wstring scriptsDir = path;
        size_t lastSlash = scriptsDir.find_last_of(L'\\');
        if (lastSlash != std::wstring::npos) {
            scriptsDir = scriptsDir.substr(0, lastSlash); // remove "Export.lua"
            std::wstring discoDir = scriptsDir + L"\\Disco";
            if (PathFileExistsW(discoDir.c_str())) {
                discoDirsToDelete.insert(discoDir);
            }
        }
    }

    // Delete collected Disco directories (recursively)
    for (const auto& discoDir : discoDirsToDelete) {
        m_logger.Log(L"Removing Disco integration directory: " + discoDir);
        std::wstring from = discoDir + L'\0';
        SHFILEOPSTRUCTW op = {};
        op.wFunc = FO_DELETE;
        op.pFrom = from.c_str();
        op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
        int result = SHFileOperationW(&op);
        if (result == 0) {
            m_logger.Log(L"Removed Disco directory: " + discoDir);
        } else {
            m_logger.LogError(L"Failed to remove Disco directory (code " + std::to_wstring(result) + L"): " + discoDir);
            allOk = false;
        }
    }

    // Remove Disco-IO directory (Scripts\DiscoIO\) which contains DiscoIOShim.lua
    // and the data subdirectory.  The entire tree is removed in one operation.
    for (const auto& path : m_modifiedExportLuaPaths) {
        std::wstring scriptsDir = path;
        size_t lastSlash = scriptsDir.find_last_of(L'\\');
        if (lastSlash == std::wstring::npos) continue;
        scriptsDir = scriptsDir.substr(0, lastSlash);

        // Remove Lua 5.4 compatible socket.dll (legacy flat deploy, kept for
        // backwards compatibility in case an older install left this file)
        std::wstring socketDllPath = scriptsDir + L"\\socket.dll";
        if (PathFileExistsW(socketDllPath.c_str())) {
            if (DeleteFileW(socketDllPath.c_str())) {
                m_logger.Log(L"Deleted socket.dll: " + socketDllPath);
            } else {
                m_logger.LogError(L"Failed to delete socket.dll: " + socketDllPath
                                  + L" (error " + std::to_wstring(GetLastError()) + L")");
                allOk = false;
            }
        }

        // Remove Scripts\DiscoIO\ directory tree (contains DiscoIOShim.lua + data)
        std::wstring discoIODir = scriptsDir + L"\\DiscoIO";
        if (PathFileExistsW(discoIODir.c_str())) {
            m_logger.Log(L"Removing Disco-IO directory: " + discoIODir);
            std::wstring fromIO = discoIODir + L'\0';
            SHFILEOPSTRUCTW opIO = {};
            opIO.wFunc  = FO_DELETE;
            opIO.pFrom  = fromIO.c_str();
            opIO.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
            int ioResult = SHFileOperationW(&opIO);
            if (ioResult == 0) {
                m_logger.Log(L"Removed Disco-IO directory: " + discoIODir);
            } else {
                m_logger.LogError(L"Failed to remove Disco-IO directory (code "
                                  + std::to_wstring(ioResult) + L"): " + discoIODir);
                allOk = false;
            }
        }
    }

    return allOk;
}

bool UninstallEngine::RemoveFiles() {
    if (m_progressCb) m_progressCb(30, L"Removing installed files...");

    bool allOk = true;

    // Delete all tracked installed files.
    // In Complete mode the running uninstaller exe is locked by Windows and cannot
    // be deleted here — that is expected. The cleanup tool removes the
    // remaining directory contents after this process has fully exited.
    for (const auto& filePath : m_installedFiles) {
        if (!PathFileExistsW(filePath.c_str())) continue;
        if (!DeleteFileW(filePath.c_str())) {
            DWORD err = GetLastError();
            if (err == ERROR_SHARING_VIOLATION || err == ERROR_ACCESS_DENIED) {
                m_logger.Log(L"Skipping locked file (will be removed by cleanup tool): " + filePath);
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
    // (Complete mode relies on cleanup tool to handle the directory.)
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

    bool allOk = true;

    // Remove application-level firewall rules
    if (!m_firewallRule.empty()) {
        if (FirewallManager::RemoveRule(m_firewallRule)) {
            m_logger.Log(L"Removed firewall rule: " + m_firewallRule);
        } else {
            m_logger.LogError(L"Failed to remove firewall rule: " + m_firewallRule);
            allOk = false;
        }
    } else {
        m_logger.Log(L"No application firewall rule recorded — skipping");
    }

    // Remove port-specific firewall rules (UDP 7779/7780)
    std::wstring portRulePrefix = L"Disco Flight Assistant Port";
    if (FirewallManager::RemovePortRules(7779, 7780, portRulePrefix)) {
        m_logger.Log(L"Removed port-specific firewall rules (UDP 7779/7780)");
    } else {
        m_logger.LogError(L"Failed to remove port-specific firewall rules");
        allOk = false;
    }

    // Remove Disco-IO port-specific firewall rules (UDP 5010/7778)
    if (FirewallManager::RemovePortRules(5010, 7778, portRulePrefix)) {
        m_logger.Log(L"Removed Disco-IO port-specific firewall rules (UDP 5010/7778)");
    } else {
        m_logger.LogError(L"Failed to remove Disco-IO port-specific firewall rules (non-fatal)");
        // Non-fatal: rules may not exist on older installs
    }

    return allOk;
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

    // In Complete mode the install directory is removed by the cleanup tool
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
