#pragma once

#include <windows.h>
#include <string>

// ============================================================================
// DiscoCleanupTool - Minimal directory deletion utility (no wxWidgets)
// ============================================================================
//
// Usage: DiscoCleanupTool.exe /CLEANUP <parentPid> "<installDir>"
//
// Behavior:
//   - Waits for parent process to exit (timeout 15s)
//   - Sleeps 500ms to release file handles
//   - Retries up to 5 times to delete installDir via SHFileOperationW
//   - Writes result to %TEMP%\DiscoUninstaller.log (appends)
//   - Returns 0 on success, 1 on failure (shows MessageBox)
//
// Build: WIN32 subsystem, no external dependencies (kernel32, shell32, shlwapi)

class CleanupTool {
public:
    struct Options {
        DWORD parentPid = 0;
        std::wstring installDir;
    };

    // Parse command line, return true if args valid
    static bool ParseCommandLine(Options& outOptions, std::wstring& outError);

    // Run the cleanup procedure
    static int Run(const Options& options);

private:
    static void Log(const std::wstring& msg);
    static bool WaitForParentExit(DWORD parentPid, DWORD timeoutMs);
    static bool DeleteInstallDir(const std::wstring& path);
};
