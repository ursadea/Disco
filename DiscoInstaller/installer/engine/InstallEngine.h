#pragma once

#include "InstallerConfig.h"
#include <functional>
#include <atomic>

// Forward declarations
class InstallLogger;
class RollbackManager;

// ============================================================================
// InstallEngine - Orchestrates all installation steps
// ============================================================================

class InstallEngine {
public:
    explicit InstallEngine(InstallerConfig& config, InstallLogger& logger, RollbackManager& rollback);

    // Called sequentially by ProgressPage worker thread
    bool RunPreChecks();          // Section 1: system probe, detect existing, detect DCS
    bool RunBackup();             // Section 3.1: backup if upgrade
    bool RunFileInstallation();   // Section 3.2–3.5: copy files
    bool RunDCSIntegration();     // Section 4: export.lua modification
    bool RunSystemIntegration();  // Section 5: registry, shortcuts, firewall
    bool RunPostInstall();        // Section 6: verification, log

    // Progress callback — called by each step; GUI binds to this
    using ProgressCallback = std::function<void(int percent, const std::wstring& statusMsg)>;
    void SetProgressCallback(ProgressCallback cb);

    // Cancel support
    void RequestCancel();
    bool IsCancelled() const;

private:
    InstallerConfig&  m_config;
    InstallLogger&    m_logger;
    RollbackManager&  m_rollback;
    ProgressCallback  m_progressCb;
    std::atomic<bool> m_cancelRequested{false};
};
