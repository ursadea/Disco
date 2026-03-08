#include "UninstallEngine.h"
#include "../../installer/logging/InstallLogger.h"

UninstallEngine::UninstallEngine(UninstallMode mode, InstallLogger& logger)
    : m_mode(mode), m_logger(logger) {
}

bool UninstallEngine::LoadInstallLog(const std::wstring& logPath) {
    // Stub implementation
    return false;
}

bool UninstallEngine::RemoveDCSIntegration() {
    // Stub implementation
    return false;
}

bool UninstallEngine::RemoveFiles() {
    // Stub implementation
    return false;
}

bool UninstallEngine::RemoveShortcuts() {
    // Stub implementation
    return false;
}

bool UninstallEngine::RemoveFirewallRules() {
    // Stub implementation
    return false;
}

bool UninstallEngine::RemoveRegistry() {
    // Stub implementation
    return false;
}

bool UninstallEngine::Verify() {
    // Stub implementation
    return false;
}

void UninstallEngine::SetProgressCallback(ProgressCallback cb) {
    m_progressCb = cb;
}

void UninstallEngine::RequestCancel() {
    m_cancelRequested = true;
}
