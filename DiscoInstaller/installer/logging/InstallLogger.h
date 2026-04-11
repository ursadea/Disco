#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <fstream>

// ============================================================================
// InstallLogger - Writes install_log.json
// ============================================================================

class InstallLogger {
public:
    explicit InstallLogger(const std::wstring& logFilePath);
    ~InstallLogger();

    void Log(const std::wstring& msg);
    void LogError(const std::wstring& msg);
    // context = calling function name; errorCode = GetLastError() value
    void LogWin32Error(const std::wstring& context, unsigned long errorCode);
    void LogException(const char* what);

    // Must be called by InstallEngine before any files are logged so that
    // WriteLogFile() records the correct installDir directly from config.
    void SetInstallPath(const std::wstring& installPath);

    // Called by FileOperations for every file copied
    void LogInstalledFile(const std::wstring& filePath);

    // Called by DCSIntegration
    void LogDCSIntegration(const std::wstring& savedGamesPath,
                           const std::wstring& exportLuaPath,
                           const std::wstring& backupPath);

    // Called by RegistryManager wrappers
    void LogRegistryKey(const std::wstring& keyPath);

    // Called by ShortcutManager
    void LogShortcut(const std::wstring& lnkPath);

    // Serializes everything to JSON install_log.json
    void WriteLogFile();

    // For uninstaller: provides the deserialized file/key/path lists
    struct InstallRecord {
        std::wstring              installDir;
        std::wstring              version;
        std::wstring              installDate;
        std::vector<std::wstring> installedFiles;
        std::vector<std::wstring> exportLuaPaths;
        std::vector<std::wstring> shortcutPaths;
        std::vector<std::wstring> registryKeys;
        std::wstring              firewallRuleName;
    };

    static InstallRecord ReadLogFile(const std::wstring& logFilePath);

private:
    std::wstring              m_logFilePath;       // JSON log (install_log.json)
    std::wstring              m_installPath;        // Recorded directly from InstallerConfig
    std::vector<std::wstring> m_installedFiles;
    std::vector<std::wstring> m_exportLuaPaths;
    std::vector<std::wstring> m_shortcutPaths;
    std::vector<std::wstring> m_registryKeys;
    std::vector<std::wstring> m_logLines;
    std::wstring              m_firewallRule;
    mutable std::mutex        m_mutex;
};
