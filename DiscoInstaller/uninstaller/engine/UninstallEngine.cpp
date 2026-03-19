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

bool UninstallEngine::LaunchCleanupBatch() {
    if (m_mode != UninstallMode::Complete || m_installDir.empty()) {
        return true;
    }

    // Build the batch file path in %Temp%
    wchar_t tempPathBuf[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPathBuf);
    std::wstring batchPath = std::wstring(tempPathBuf) + L"disco_uninstall_cleanup.bat";

    // Convert install directory to ANSI for use in the batch file content.
    // Batch files on Windows are processed in the system ANSI code page.
    int ansiLen = WideCharToMultiByte(CP_ACP, 0, m_installDir.c_str(), -1,
                                      nullptr, 0, nullptr, nullptr);
    std::string installDirA(static_cast<size_t>(ansiLen - 1), '\0');
    WideCharToMultiByte(CP_ACP, 0, m_installDir.c_str(), -1,
                        installDirA.data(), ansiLen, nullptr, nullptr);

    // The batch loops until DiscoUninstaller.exe is no longer in the process list,
    // then kills any running DiscoFlightAssistant.exe (which holds disco.log open),
    // and retries rmdir until the install directory is gone or the retry limit is
    // reached. A retry loop is essential: a single rmdir attempt silently aborts
    // on the first locked file and leaves the entire directory tree intact.
    std::string batchContent =
        "@echo off\r\n"
        "set RETRIES=0\r\n"
        ":waitloop\r\n"
        "set /a RETRIES+=1\r\n"
        "if %RETRIES% gtr 60 goto cleanup\r\n"
        "tasklist /FI \"IMAGENAME eq DiscoUninstaller.exe\" 2>NUL"
            " | find /I \"DiscoUninstaller.exe\" >NUL\r\n"
        "if %ERRORLEVEL%==0 (\r\n"
        "    timeout /t 1 /nobreak >nul\r\n"
        "    goto waitloop\r\n"
        ")\r\n"
        ":cleanup\r\n"
        "taskkill /F /IM DiscoFlightAssistant.exe 2>NUL\r\n"
        "timeout /t 1 /nobreak >nul\r\n"
        "set RMRETRIES=0\r\n"
        ":rmloop\r\n"
        "set /a RMRETRIES+=1\r\n"
        "if %RMRETRIES% gtr 10 goto done\r\n"
        "rmdir /s /q \"" + installDirA + "\"\r\n"
        "if exist \"" + installDirA + "\" (\r\n"
        "    timeout /t 2 /nobreak >nul\r\n"
        "    goto rmloop\r\n"
        ")\r\n"
        ":done\r\n"
        "del /f /q \"%~f0\"\r\n";

    // Write the batch file via Win32 so we control the exact bytes (no BOM, ANSI)
    HANDLE hFile = CreateFileW(batchPath.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        m_logger.LogError(L"Failed to create cleanup batch file: " + batchPath
                          + L" (error " + std::to_wstring(GetLastError()) + L")");
        return false;
    }

    DWORD written = 0;
    BOOL ok = WriteFile(hFile, batchContent.c_str(),
                        static_cast<DWORD>(batchContent.size()), &written, nullptr);
    CloseHandle(hFile);

    if (!ok || written != static_cast<DWORD>(batchContent.size())) {
        m_logger.LogError(L"Failed to write cleanup batch file: " + batchPath);
        return false;
    }

    // Launch the batch detached and hidden; it will wait for this process to exit.
    // Double outer quotes ("" ... "") are required by cmd.exe /C so that a batch
    // path containing spaces (e.g. a %TEMP% under a username with a space) is
    // passed correctly: cmd strips the outermost pair, leaving a quoted path.
    std::wstring cmdLine = L"cmd.exe /C \"\"" + batchPath + L"\"\"";
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};

    if (!CreateProcessW(nullptr, cmdLine.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW | DETACHED_PROCESS,
                        nullptr, nullptr, &si, &pi)) {
        m_logger.LogError(L"Failed to launch cleanup batch process (error "
                          + std::to_wstring(GetLastError()) + L")");
        return false;
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    m_logger.Log(L"Cleanup batch launched: " + batchPath);
    m_logger.Log(L"Install directory scheduled for removal after process exit: " + m_installDir);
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
    }
    return allOk;
}

static void RecursiveCleanDir(const std::wstring& dir,
                              const std::wstring& skipFile,
                              InstallLogger& logger)
{
    WIN32_FIND_DATAW ffd = {};
    HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &ffd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    std::vector<std::wstring> subdirs;
    do {
        if (wcscmp(ffd.cFileName, L".") == 0 || wcscmp(ffd.cFileName, L"..") == 0) continue;
        std::wstring fullPath = dir + L"\\" + ffd.cFileName;
        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            subdirs.push_back(fullPath);
        } else {
            if (_wcsicmp(fullPath.c_str(), skipFile.c_str()) == 0) {
                logger.Log(L"Skipping (cleanup batch removes after exit): " + fullPath);
                continue;
            }
            if (DeleteFileW(fullPath.c_str())) {
                logger.Log(L"Deleted: " + fullPath);
            } else {
                DWORD err = GetLastError();
                if (!MoveFileExW(fullPath.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT))
                    logger.LogError(L"Failed to delete: " + fullPath + L" (error " + std::to_wstring(err) + L")");
                else
                    logger.Log(L"Scheduled for reboot deletion: " + fullPath);
            }
        }
    } while (FindNextFileW(hFind, &ffd));
    FindClose(hFind);

    for (const auto& subdir : subdirs) {
        RecursiveCleanDir(subdir, skipFile, logger);
        if (RemoveDirectoryW(subdir.c_str()))
            logger.Log(L"Removed directory: " + subdir);
    }
}

bool UninstallEngine::RemoveFiles() {
    if (m_progressCb) m_progressCb(30, L"Removing installed files...");

    wchar_t exePathBuf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePathBuf, MAX_PATH);
    std::wstring uninstallerPath = exePathBuf;

    bool allOk = true;

    if (m_mode == UninstallMode::Complete) {
        // Scan the actual directory tree to catch untracked files (runtime logs, etc.)
        if (!m_installDir.empty() && PathFileExistsW(m_installDir.c_str())) {
            RecursiveCleanDir(m_installDir, uninstallerPath, m_logger);
            // Remove the root install dir itself (succeeds only if nothing locked remains)
            if (RemoveDirectoryW(m_installDir.c_str()))
                m_logger.Log(L"Removed install directory: " + m_installDir);
            else
                m_logger.Log(L"Install directory not yet empty; cleanup batch will remove it after process exit.");
        }
        return allOk;
    }

    // KeepUserData / DCSIntegrationOnly: delete only tracked files
    for (const auto& filePath : m_installedFiles) {
        if (!PathFileExistsW(filePath.c_str())) continue;
        if (_wcsicmp(filePath.c_str(), uninstallerPath.c_str()) == 0) {
            m_logger.Log(L"Skipping uninstaller executable: " + filePath);
            continue;
        }
        if (!DeleteFileW(filePath.c_str())) {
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

    // In KeepUserData / DCSIntegrationOnly modes only individual tracked files
    // were removed above.  Do NOT wipe the install directory — the user
    // explicitly asked to keep their data.  Only attempt to remove empty
    // leaf directories left behind after the tracked-file deletions.
    if (m_mode != UninstallMode::KeepUserData &&
        m_mode != UninstallMode::DCSIntegrationOnly) {
        if (!m_installDir.empty() && PathFileExistsW(m_installDir.c_str())) {
            // Try a simple RemoveDirectoryW first (succeeds when empty).
            // If files still remain the cleanup batch will finish the job.
            if (!RemoveDirectoryW(m_installDir.c_str())) {
                m_logger.Log(L"Install directory not yet empty; cleanup batch will remove it after process exit.");
            } else {
                m_logger.Log(L"Removed install directory: " + m_installDir);
            }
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

    // In Complete mode the install directory is removed by the cleanup batch after
    // this process exits — it will still exist here, so skip that check.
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

