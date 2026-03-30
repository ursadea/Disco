#include "InstallEngine.h"
#include "logging/InstallLogger.h"
#include "logging/RollbackManager.h"
#include "RegistryManager.h"
#include "FileOperations.h"
#include "PayloadExtractor.h"
#include "ShortcutManager.h"
#include "FirewallManager.h"
#include "dcs/DCSIntegration.h"
#include <windows.h>
#include <shlobj.h>

InstallEngine::InstallEngine(InstallerConfig& config, InstallLogger& logger, RollbackManager& rollback)
    : m_config(config), m_logger(logger), m_rollback(rollback), m_cancelRequested(false) {
}

bool InstallEngine::RunPreChecks() {
    if (m_progressCb) {
        m_progressCb(5, L"Running pre-install checks...");
    }

    if (m_cancelRequested) {
        return false;
    }

    // Set the install path immediately so WriteLogFile() always knows where to
    // write install_log.json, regardless of whether later phases succeed.
    m_logger.SetInstallPath(m_config.installPath);

    // Log key config so we can see it in the diagnostic log
    m_logger.Log(L"[PHASE] RunPreChecks ----------------------------------------");
    m_logger.Log(L"  Install path : " + m_config.installPath);
    m_logger.Log(L"  IsAdmin      : " + std::wstring(m_config.isAdmin  ? L"YES" : L"NO"));
    m_logger.Log(L"  IsX64        : " + std::wstring(m_config.isX64    ? L"YES" : L"NO"));
    m_logger.Log(L"  OS Version   : " + m_config.detectedOSVersion);
    m_logger.Log(L"  DCS instances detected: " + std::to_wstring(m_config.dcsInstances.size()));
    for (const auto& dcs : m_config.dcsInstances) {
        m_logger.Log(L"    [" + std::wstring(dcs.selected ? L"SELECTED" : L"        ") + L"] "
                     + dcs.name + L" -> " + dcs.installPath);
        m_logger.Log(L"      Saved Games: " + dcs.savedGamesPath);
    }
    m_logger.Log(L"  Desktop shortcut  : " + std::wstring(m_config.shortcuts.desktopShortcut ? L"YES" : L"NO"));
    m_logger.Log(L"  Start menu folder : " + std::wstring(m_config.shortcuts.startMenuFolder ? L"YES" : L"NO"));
    m_logger.Log(L"----------------------------");

    m_logger.Log(L"Pre-checks complete");
    return true;
}

bool InstallEngine::RunBackup() {
    if (m_progressCb) {
        m_progressCb(15, L"Preparing backups...");
    }

    if (m_cancelRequested) {
        return false;
    }

    m_logger.Log(L"[PHASE] RunBackup -------------------------------------------");
    m_logger.Log(L"Backup phase complete");
    return true;
}

bool InstallEngine::RunFileInstallation() {
    if (m_progressCb) {
        m_progressCb(20, L"Extracting installer payload...");
    }

    if (m_cancelRequested) {
        return false;
    }

    m_logger.Log(L"[PHASE] RunFileInstallation ---------------------------------");

    const std::wstring payloadRoot = PayloadExtractor::Extract();
    if (payloadRoot.empty()) {
        m_logger.LogError(L"Payload extraction failed: " + PayloadExtractor::GetLastError());
        return false;
    }

    if (m_progressCb) {
        m_progressCb(25, L"Installer payload extracted");
        m_progressCb(35, L"Installing application files...");
    }

    m_logger.Log(L"Payload extracted to: " + payloadRoot);
    m_config.payloadRoot = payloadRoot;
    m_rollback.Push([payloadRoot]() { PayloadExtractor::Cleanup(payloadRoot); });

    FileOperations fileOps(m_rollback, m_logger);

    auto pathExists = [](const std::wstring& path) {
        DWORD attrs = GetFileAttributesW(path.c_str());
        return attrs != INVALID_FILE_ATTRIBUTES;
    };

    if (!fileOps.CreateDir(m_config.installPath)) {
        m_logger.LogError(L"Failed to create install root: " + m_config.installPath);
        return false;
    }

    const std::wstring payloadBin    = payloadRoot + L"\\bin";
    const std::wstring payloadConfig = payloadRoot + L"\\config";
    const std::wstring payloadRedist = payloadRoot + L"\\redist";

    if (pathExists(payloadBin)) {
        if (!fileOps.CopyDirTree(payloadBin, m_config.installPath + L"\\bin")) {
            m_logger.LogError(L"Failed to copy payload bin directory from: " + payloadBin);
            return false;
        }
    }

    // Create logs/ inside the now-existing bin/ directory and grant the
    // built-in Users group (S-1-5-32-545) write access so Disco Flight
    // Assistant can log at runtime without requiring administrator rights.
    {
        const std::wstring logsDir = m_config.installPath + L"\\bin\\logs";
        if (!fileOps.CreateDir(logsDir)) {
            m_logger.LogError(L"Failed to create logs directory: " + logsDir);
            return false;
        }
        // Grant the built-in Users group write access to the logs directory.
        // Use CreateProcessW to invoke icacls.exe directly — no cmd.exe shell
        // is involved, so there is no risk of command injection via logsDir.
        {
            std::wstring icaclsArgs =
                L"icacls.exe \"" + logsDir + L"\" /grant *S-1-5-32-545:(OI)(CI)W /T /Q";
            STARTUPINFOW si = {};
            si.cb = sizeof(si);
            si.dwFlags = STARTF_USESHOWWINDOW;
            si.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION pi = {};

            if (CreateProcessW(nullptr, icaclsArgs.data(), nullptr, nullptr,
                               FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                WaitForSingleObject(pi.hProcess, 10000);
                DWORD exitCode = 0;
                GetExitCodeProcess(pi.hProcess, &exitCode);
                CloseHandle(pi.hProcess);
                CloseHandle(pi.hThread);
                if (exitCode != 0) {
                    m_logger.LogError(L"icacls failed with exit code "
                                      + std::to_wstring(exitCode)
                                      + L" for: " + logsDir);
                }
            } else {
                m_logger.LogError(L"Failed to launch icacls.exe (error "
                                  + std::to_wstring(GetLastError()) + L")");
            }
        }
    }

    if (pathExists(payloadConfig)) {
        if (!fileOps.CopyDirTree(payloadConfig, m_config.installPath + L"\\config")) {
            m_logger.LogError(L"Failed to copy payload config directory from: " + payloadConfig);
            return false;
        }
    }

    if (pathExists(payloadRedist)) {
        if (!fileOps.CopyDirTree(payloadRedist, m_config.installPath + L"\\redist")) {
            m_logger.LogError(L"Failed to copy payload redist directory from: " + payloadRedist);
            return false;
        }
    }

    m_logger.Log(L"File installation phase complete");
    return true;
}

bool InstallEngine::RunDCSIntegration() {
    if (m_progressCb) {
        m_progressCb(50, L"Integrating with DCS World...");
    }

    if (m_cancelRequested) {
        return false;
    }

    m_logger.Log(L"[PHASE] RunDCSIntegration -----------------------------------");
    bool hasSelection = false;
    for (const auto& dcs : m_config.dcsInstances) {
        if (dcs.selected) {
            hasSelection = true;
            break;
        }
    }

    if (!hasSelection) {
        m_logger.Log(L"DCS integration skipped (no selected DCS instances)");
        return true;
    }

    return DCSIntegration::RunInstall(m_config, m_logger, m_rollback);
}

bool InstallEngine::RunSystemIntegration() {
    if (m_progressCb) {
        m_progressCb(60, L"Configuring system integration...");
    }

    m_logger.Log(L"[PHASE] RunSystemIntegration --------------------------------");
    m_logger.Log(L"Starting system integration");

    // ========================================================================
    // Registry Setup
    // ========================================================================

    if (m_progressCb) {
        m_progressCb(61, L"Creating registry entries...");
    }

    // Standard Windows uninstall key — required for Settings > Apps
    const std::wstring baseKey =
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Disco Flight Assistant";
    m_logger.Log(L"Writing uninstall registry key: HKLM\\" + baseKey);

    // Dedicated application key — read by the uninstaller to locate install_log.json
    const std::wstring appKey = L"SOFTWARE\\Disco Flight Assistant";
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, appKey,
                                       L"InstallPath", m_config.installPath)) {
        m_logger.LogWin32Error(L"Registry WriteString app InstallPath", GetLastError());
        return false;
    }
    m_logger.LogRegistryKey(appKey + L"\\InstallPath");
    m_rollback.Push([appKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, appKey, L"InstallPath");
    });

    // 1. InstallPath (uninstall key)
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, baseKey,
                                       L"InstallPath", m_config.installPath)) {
        m_logger.LogWin32Error(L"Registry WriteString InstallPath", GetLastError());
        return false;
    }
    m_logger.LogRegistryKey(baseKey + L"\\InstallPath");
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"InstallPath");
    });

    // 2. Version
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, baseKey,
                                       L"Version", L"1.0.0")) {
        m_logger.LogWin32Error(L"Registry WriteString Version", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"Version");
    });

    // 3. DisplayName (for Add/Remove Programs)
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, baseKey,
                                       L"DisplayName", L"Disco Flight Assistant")) {
        m_logger.LogWin32Error(L"Registry WriteString DisplayName", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"DisplayName");
    });

    // 4. Publisher
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, baseKey,
                                       L"Publisher", L"Disco Flight Assistant Team")) {
        m_logger.LogWin32Error(L"Registry WriteString Publisher", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"Publisher");
    });

    // 5. UninstallString
    std::wstring uninstallString = m_config.installPath + L"\\bin\\DiscoUninstaller.exe";
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, baseKey,
                                       L"UninstallString", uninstallString)) {
        m_logger.LogWin32Error(L"Registry WriteString UninstallString", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"UninstallString");
    });

    // 6. DisplayIcon — point at the dedicated .ico file installed to bin/
    std::wstring iconPath = m_config.installPath + L"\\bin\\app_icon.ico";
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, baseKey,
                                       L"DisplayIcon", iconPath)) {
        m_logger.LogWin32Error(L"Registry WriteString DisplayIcon", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"DisplayIcon");
    });

    // 7. InstallDate (YYYYMMDD format)
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t dateStr[16];
    swprintf_s(dateStr, L"%04d%02d%02d", st.wYear, st.wMonth, st.wDay);
    if (!RegistryManager::WriteString(HKEY_LOCAL_MACHINE, baseKey,
                                       L"InstallDate", dateStr)) {
        m_logger.LogWin32Error(L"Registry WriteString InstallDate", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"InstallDate");
    });

    // 8. EstimatedSize (in KB)
    DWORD sizeKB = static_cast<DWORD>(m_config.requiredDiskBytes / 1024);
    if (!RegistryManager::WriteDword(HKEY_LOCAL_MACHINE, baseKey,
                                      L"EstimatedSize", sizeKB)) {
        m_logger.LogWin32Error(L"Registry WriteDword EstimatedSize", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"EstimatedSize");
    });

    // 9. NoModify (DWORD = 1)
    if (!RegistryManager::WriteDword(HKEY_LOCAL_MACHINE, baseKey,
                                      L"NoModify", 1)) {
        m_logger.LogWin32Error(L"Registry WriteDword NoModify", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"NoModify");
    });

    // 10. NoRepair (DWORD = 1)
    if (!RegistryManager::WriteDword(HKEY_LOCAL_MACHINE, baseKey,
                                      L"NoRepair", 1)) {
        m_logger.LogWin32Error(L"Registry WriteDword NoRepair", GetLastError());
        return false;
    }
    m_rollback.Push([baseKey]() {
        RegistryManager::DeleteValue(HKEY_LOCAL_MACHINE, baseKey, L"NoRepair");
    });

    m_logger.Log(L"Registry entries created successfully");

    // ========================================================================
    // Shortcuts
    // ========================================================================

    if (m_progressCb) {
        m_progressCb(70, L"Creating shortcuts...");
    }

    std::wstring exePath = m_config.installPath + L"\\bin\\DiscoFlightAssistant.exe";

    // Get Start Menu Programs folder
    PWSTR startMenuPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Programs, 0, nullptr, &startMenuPath))) {
        std::wstring startMenuFolder = std::wstring(startMenuPath) + L"\\Disco Flight Assistant";
        CoTaskMemFree(startMenuPath);

        // Create Start Menu folder
        CreateDirectoryW(startMenuFolder.c_str(), nullptr);

        // 1. Main application shortcut in Start Menu
        if (m_config.shortcuts.startMenuFolder) {
            std::wstring mainShortcut = startMenuFolder + L"\\Disco Flight Assistant.lnk";
            m_logger.Log(L"Creating Start Menu shortcut: " + mainShortcut);
            m_logger.Log(L"  Target: " + exePath);
            if (ShortcutManager::CreateShortcut(
                    mainShortcut,
                    exePath,
                    L"",
                    m_config.installPath,
                    L"Disco Flight Assistant - Voice Control for DCS World",
                    exePath,
                    0)) {

                m_logger.LogShortcut(mainShortcut);
                m_rollback.Push([mainShortcut]() {
                    ShortcutManager::DeleteShortcut(mainShortcut);
                });
            } else {
                m_logger.LogWin32Error(L"CreateShortcut (Start Menu)", GetLastError());
            }

            // 2. Uninstaller shortcut in Start Menu
            std::wstring uninstallShortcut = startMenuFolder + L"\\Uninstall.lnk";
            m_logger.Log(L"Creating Uninstall shortcut: " + uninstallShortcut);
            if (ShortcutManager::CreateShortcut(
                    uninstallShortcut,
                    uninstallString,
                    L"",
                    m_config.installPath,
                    L"Uninstall Disco Flight Assistant",
                    uninstallString,
                    0)) {

                m_logger.LogShortcut(uninstallShortcut);
                m_rollback.Push([uninstallShortcut, startMenuFolder]() {
                    ShortcutManager::DeleteShortcut(uninstallShortcut);
                    RemoveDirectoryW(startMenuFolder.c_str());
                });
            } else {
                m_logger.LogWin32Error(L"CreateShortcut (Uninstall)", GetLastError());
            }
        }

        // 3. Desktop shortcut (optional)
        if (m_config.shortcuts.desktopShortcut) {
            PWSTR desktopPath = nullptr;
            if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &desktopPath))) {
                std::wstring desktopShortcut = std::wstring(desktopPath) +
                                                L"\\Disco Flight Assistant.lnk";
                CoTaskMemFree(desktopPath);
                m_logger.Log(L"Creating Desktop shortcut: " + desktopShortcut);
                if (ShortcutManager::CreateShortcut(
                        desktopShortcut,
                        exePath,
                        L"",
                        m_config.installPath,
                        L"Disco Flight Assistant - Voice Control for DCS World",
                        exePath,
                        0)) {

                    m_logger.LogShortcut(desktopShortcut);
                    m_rollback.Push([desktopShortcut]() {
                        ShortcutManager::DeleteShortcut(desktopShortcut);
                    });
                } else {
                    m_logger.LogWin32Error(L"CreateShortcut (Desktop)", GetLastError());
                }
            } else {
                m_logger.LogWin32Error(L"SHGetKnownFolderPath Desktop", GetLastError());
            }
        }
    }

    m_logger.Log(L"Shortcuts created successfully");

    // ========================================================================
    // Windows Firewall
    // ========================================================================

    if (m_progressCb) {
        m_progressCb(80, L"Configuring Windows Firewall...");
    }

    std::wstring firewallRuleName = L"Disco Flight Assistant";
    if (FirewallManager::AddApplicationRule(
            exePath,
            firewallRuleName,
            L"Allow Disco Flight Assistant to communicate with DCS World")) {

        m_logger.Log(L"Firewall rules created: " + firewallRuleName);
        m_rollback.Push([firewallRuleName]() {
            FirewallManager::RemoveRule(firewallRuleName);
        });
    } else {
        m_logger.LogError(L"Failed to create firewall rules (non-fatal)");
        // Don't fail installation if firewall setup fails
    }

    // Add port-specific rules for DCS communication
    // UDP 7779: DCS -> Disco (telemetry)
    // UDP 7780: Disco -> DCS (commands)
    std::wstring portRulePrefix = L"Disco Flight Assistant Port";
    if (FirewallManager::AddPortRules(
            7779, 7780,
            portRulePrefix,
            L"Allow DCS World UDP communication for Disco Flight Assistant")) {

        m_logger.Log(L"Port-specific firewall rules created (UDP 7779/7780)");
        m_rollback.Push([portRulePrefix]() {
            FirewallManager::RemovePortRules(7779, 7780, portRulePrefix);
        });
    } else {
        m_logger.LogError(L"Failed to create port-specific firewall rules (non-fatal)");
    }

    m_logger.Log(L"System integration completed successfully");

    if (m_progressCb) {
        m_progressCb(85, L"System integration complete");
    }

    return true;
}

bool InstallEngine::RunPostInstall() {
    if (m_progressCb) {
        m_progressCb(95, L"Finalizing installation...");
    }

    if (m_cancelRequested) {
        return false;
    }

    m_logger.Log(L"[PHASE] RunPostInstall --------------------------------------");
    m_logger.Log(L"Post-install tasks complete");

    // Persist install_log.json now while the install directory is guaranteed
    // to exist and all phases have recorded their data.
    m_logger.WriteLogFile();

    return true;
}

void InstallEngine::SetProgressCallback(ProgressCallback cb) {
    m_progressCb = cb;
}

void InstallEngine::RequestCancel() {
    m_cancelRequested = true;
}

bool InstallEngine::IsCancelled() const {
    return m_cancelRequested;
}
