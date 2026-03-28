#pragma once

#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <windows.h>

// Forward declarations
class InstallLogger;

// ============================================================================
// UninstallEngine - Orchestrates all uninstallation steps
// ============================================================================

enum class UninstallMode {
    Complete,          // Remove everything
    KeepUserData,      // Remove app but preserve configs/checklists
    DCSIntegrationOnly // Only remove export.lua entries
};

class UninstallEngine {
public:
    explicit UninstallEngine(UninstallMode mode, InstallLogger& logger);

    bool LoadInstallLog(const std::wstring& logPath);
    bool PrepareCleanupTool(DWORD parentPid);
    bool LaunchCleanupTool();
    bool RemoveDCSIntegration();
    bool RemoveFiles();
    bool RemoveShortcuts();
    bool RemoveFirewallRules();
    bool RemoveRegistry();
    bool Verify();

    // Getter for install directory (used by uninstaller for self-deletion)
    const std::wstring& GetInstallDir() const { return m_installDir; }

    using ProgressCallback = std::function<void(int percent, const std::wstring& statusMsg)>;
    void SetProgressCallback(ProgressCallback cb);
    void RequestCancel();

private:
    UninstallMode     m_mode;
    InstallLogger&    m_logger;
    ProgressCallback  m_progressCb;
    std::atomic<bool> m_cancelRequested{false};
    
    // Populated from install_log.json:
    std::vector<std::wstring> m_installedFiles;
    std::vector<std::wstring> m_modifiedExportLuaPaths;
    std::wstring m_installDir;
    std::vector<std::wstring> m_shortcuts;
    std::vector<std::wstring> m_registryKeys;
    std::wstring m_firewallRule;

    // Cleanup tool state (for Complete mode)
    std::wstring m_cleanupToolTempPath;
    std::wstring m_cleanupParams;
};
