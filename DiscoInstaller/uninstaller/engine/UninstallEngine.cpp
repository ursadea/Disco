#include "UninstallEngine.h"
#include "../../installer/logging/InstallLogger.h"
#include "../../installer/dcs/ExportLuaEditor.h"
#include "../../installer/engine/RegistryManager.h"
#include "../../installer/engine/ShortcutManager.h"
#include "../../installer/engine/FirewallManager.h"
#include <windows.h>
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
    }
    return allOk;
}

bool UninstallEngine::RemoveFiles() {
     if (m_progressCb) m_progressCb(30, L"Removing installed files...");

     // Get the path of the currently running uninstaller executable
     wchar_t exePath[MAX_PATH];
     GetModuleFileNameW(nullptr, exePath, MAX_PATH);
     std::wstring uninstallerPath = exePath;

     bool allOk = true;

     // Delete individual tracked files, skipping the uninstaller executable
     for (const auto& filePath : m_installedFiles) {
         if (!PathFileExistsW(filePath.c_str())) continue;

         // Skip the uninstaller executable
         if (filePath == uninstallerPath) {
             m_logger.Log(L"Skipping uninstaller executable: " + filePath);
             continue;
         }

         if (!DeleteFileW(filePath.c_str())) {
             // If locked, schedule deletion on reboot
             if (!MoveFileExW(filePath.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT)) {
                 m_logger.LogError(L"Failed to delete file: " + filePath);
                 allOk = false;
             } else {
                 m_logger.Log(L"Scheduled for reboot deletion: " + filePath);
             }
         } else {
             m_logger.Log(L"Deleted: " + filePath);
         }
     }

     // In Complete mode, we do not remove the install directory here.
     // It will be removed by the self-deletion batch file after the uninstaller exits.
     if (m_mode == UninstallMode::Complete) {
         m_logger.Log(L"Complete mode: skipping install directory removal; will be handled by self-deletion batch file.");
         return allOk;
     }

     // For KeepUserData mode, we try to remove the install directory if it exists.
     if (!m_installDir.empty() && PathFileExistsW(m_installDir.c_str())) {
         // Use SHFileOperationW to recursively delete the directory
         std::wstring from = m_installDir + L'\0'; // double-null terminated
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

    // Check install directory no longer exists
    if (!m_installDir.empty() && PathFileExistsW(m_installDir.c_str())) {
        m_logger.LogError(L"Install directory still present after uninstall: " + m_installDir);
        clean = false;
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

