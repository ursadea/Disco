#include "FileOperations.h"
#include "logging/RollbackManager.h"
#include "logging/InstallLogger.h"
#include <windows.h>
#include <shlwapi.h>
#include <sstream>
#include <iomanip>
#include <vector>

// Undefine Windows macros that conflict with our method names
#ifdef CopyFile
#undef CopyFile
#endif

#ifdef DeleteFile
#undef DeleteFile
#endif

#pragma comment(lib, "shlwapi.lib")

FileOperations::FileOperations(RollbackManager& rollback, InstallLogger& logger)
    : m_rollback(rollback), m_logger(logger) {
}

bool FileOperations::CreateDir(const std::wstring& path) {
    // Check if directory already exists
    if (PathFileExistsW(path.c_str())) {
        DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
            // Directory already exists - not an error
            return true;
        }
    }

    // Create the directory
    if (!CreateDirectoryW(path.c_str(), nullptr)) {
        DWORD error = GetLastError();
        if (error != ERROR_ALREADY_EXISTS) {
            m_logger.LogError(L"Failed to create directory: " + path);
            return false;
        }
    }

    m_logger.Log(L"Created directory: " + path);

    // Register rollback: remove the directory if it's empty
    m_rollback.Push([this, path]() {
        RemoveEmptyDir(path);
    });

    return true;
}

bool FileOperations::CopyFile(const std::wstring& src, const std::wstring& dst) {
    // Ensure destination directory exists
    size_t lastSlash = dst.find_last_of(L'\\');
    if (lastSlash != std::wstring::npos) {
        std::wstring dstDir = dst.substr(0, lastSlash);
        if (!PathFileExistsW(dstDir.c_str())) {
            if (!CreateDir(dstDir)) {
                return false;
            }
        }
    }

    // Copy the file (don't fail if destination exists - overwrite it)
    if (!CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
        DWORD error = GetLastError();
        m_logger.LogWin32Error(L"CopyFile: " + src + L" -> " + dst, error);

        // If the destination is a running executable (e.g. the user reinstalls
        // while the app is open), CopyFileW fails with ERROR_SHARING_VIOLATION.
        // Rename the locked file out of the way so the new copy can land.
        // The renamed file stays locked until the process exits; Windows cleans
        // it up on next boot via the standard file-replace mechanism.
        if (error == ERROR_SHARING_VIOLATION && PathFileExistsW(dst.c_str())) {
            std::wstring dstOld = dst + L".old";
            // Remove any leftover .old file from a previous attempt
            ::DeleteFileW(dstOld.c_str());
            if (MoveFileExW(dst.c_str(), dstOld.c_str(), 0)) {
                // Schedule the .old file for deletion on next reboot
                MoveFileExW(dstOld.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
                // Now retry the copy into the vacated destination path
                if (CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
                    m_logger.Log(L"Replaced locked file via rename-and-copy: " + dst);
                } else {
                    DWORD retryError = GetLastError();
                    m_logger.LogWin32Error(L"CopyFile retry after rename: " + dst, retryError);
                    return false;
                }
            } else {
                m_logger.LogWin32Error(L"MoveFileEx (rename locked file): " + dst, GetLastError());
                return false;
            }
        } else {
            return false;
        }
    }

    m_logger.LogInstalledFile(dst);

    // Register rollback: delete the destination file
    std::wstring dstCopy = dst; // Copy for lambda capture
    m_rollback.Push([this, dstCopy]() {
        this->DeleteFile(dstCopy, false); // Don't schedule for reboot in rollback
    });

    return true;
}

bool FileOperations::CopyDirTree(const std::wstring& srcDir, const std::wstring& dstDir) {
    // Create destination directory
    if (!CreateDir(dstDir)) {
        return false;
    }

    // Find all files in source directory
    std::wstring searchPath = srcDir + L"\\*";
    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(searchPath.c_str(), &findData);

    if (hFind == INVALID_HANDLE_VALUE) {
        m_logger.LogError(L"Failed to enumerate directory: " + srcDir);
        return false;
    }

    bool success = true;

    do {
        std::wstring fileName = findData.cFileName;

        // Skip . and ..
        if (fileName == L"." || fileName == L"..") {
            continue;
        }

        std::wstring srcPath = srcDir + L"\\" + fileName;
        std::wstring dstPath = dstDir + L"\\" + fileName;

        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            // Recursively copy subdirectory
            if (!CopyDirTree(srcPath, dstPath)) {
                success = false;
                break;
            }
        } else {
            // Copy file
            if (!CopyFile(srcPath, dstPath)) {
                success = false;
                break;
            }
        }
    } while (FindNextFileW(hFind, &findData));

    FindClose(hFind);
    return success;
}

std::wstring FileOperations::BackupFile(const std::wstring& filePath) {
    // Check if source file exists
    if (!PathFileExistsW(filePath.c_str())) {
        m_logger.LogError(L"Cannot backup non-existent file: " + filePath);
        return L"";
    }

    // Generate timestamp suffix: .bak.YYYYMMDD_HHMMSS
    SYSTEMTIME st;
    GetLocalTime(&st);

    std::wstringstream timestamp;
    timestamp << L".bak."
              << std::setfill(L'0') << std::setw(4) << st.wYear
              << std::setw(2) << st.wMonth
              << std::setw(2) << st.wDay
              << L"_"
              << std::setw(2) << st.wHour
              << std::setw(2) << st.wMinute
              << std::setw(2) << st.wSecond;

    std::wstring backupPath = filePath + timestamp.str();

    // Copy the file to backup location
    if (!CopyFileW(filePath.c_str(), backupPath.c_str(), FALSE)) {
        DWORD error = GetLastError();
        m_logger.LogWin32Error(L"BackupFile: " + filePath + L" -> " + backupPath, error);
        return L"";
    }

    m_logger.Log(L"Created backup: " + backupPath);
    return backupPath;
}

bool FileOperations::DeleteFile(const std::wstring& path, bool scheduleIfLocked) {
    // Check if file exists
    if (!PathFileExistsW(path.c_str())) {
        // File doesn't exist - that's success for deletion
        return true;
    }

    // Try to delete the file
    if (DeleteFileW(path.c_str())) {
        m_logger.Log(L"Deleted file: " + path);
        return true;
    }

    DWORD error = GetLastError();

    // If file is locked, schedule for deletion on next reboot
    if (scheduleIfLocked && 
        (error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION)) {

        if (MoveFileExW(path.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT)) {
            m_logger.Log(L"Scheduled for reboot deletion: " + path);
            return true;
        } else {
            m_logger.LogError(L"Failed to schedule reboot deletion: " + path);
            return false;
        }
    }

    m_logger.LogError(L"Failed to delete file: " + path);
    return false;
}

bool FileOperations::RemoveEmptyDir(const std::wstring& path) {
    // Check if directory exists
    if (!PathFileExistsW(path.c_str())) {
        return true; // Already gone
    }

    // Check if it's actually a directory
    DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        return false; // Not a directory
    }

    // Try to remove the directory (will only succeed if empty)
    if (RemoveDirectoryW(path.c_str())) {
        m_logger.Log(L"Removed empty directory: " + path);
        return true;
    }

    DWORD error = GetLastError();
    if (error == ERROR_DIR_NOT_EMPTY) {
        // Directory not empty - not an error for this function
        return true;
    }

    return false;
}

bool FileOperations::SetReadOnly(const std::wstring& path, bool readOnly) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        m_logger.LogError(L"Failed to get file attributes: " + path);
        return false;
    }

    DWORD newAttrs = attrs;
    if (readOnly) {
        newAttrs |= FILE_ATTRIBUTE_READONLY;
    } else {
        newAttrs &= ~FILE_ATTRIBUTE_READONLY;
    }

    // No change needed
    if (newAttrs == attrs) {
        return true;
    }

    if (!SetFileAttributesW(path.c_str(), newAttrs)) {
        m_logger.LogError(L"Failed to set file attributes: " + path);
        return false;
    }

    m_logger.Log((readOnly ? L"Set read-only: " : L"Removed read-only: ") + path);
    return true;
}
