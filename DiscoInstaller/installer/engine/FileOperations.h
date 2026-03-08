#pragma once

#include <string>

// Forward declarations
class RollbackManager;
class InstallLogger;

// ============================================================================
// FileOperations - File/directory operations with rollback support
// ============================================================================

class FileOperations {
public:
    explicit FileOperations(RollbackManager& rollback, InstallLogger& logger);

    // Creates directory; registers rollback to remove it if empty
    bool CreateDir(const std::wstring& path);

    // Copies file; registers rollback to delete destination
    bool CopyFile(const std::wstring& src, const std::wstring& dst);

    // Copies entire directory tree
    bool CopyDirTree(const std::wstring& srcDir, const std::wstring& dstDir);

    // Creates a timestamped backup copy of a file
    // Returns backup path (used by DCS integration and upgrade backup)
    std::wstring BackupFile(const std::wstring& filePath);

    // Deletes file; if locked, schedules via MoveFileExW MOVEFILE_DELAY_UNTIL_REBOOT
    bool DeleteFile(const std::wstring& path, bool scheduleIfLocked = true);

    // Removes directory if empty
    bool RemoveEmptyDir(const std::wstring& path);

    // Sets file as read-only or read-write
    bool SetReadOnly(const std::wstring& path, bool readOnly);

private:
    RollbackManager& m_rollback;
    InstallLogger&   m_logger;
};
