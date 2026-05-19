#include "CleanupTool.h"
#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <cstdio>
#include <string>
#include <sstream>
#include <iomanip>
#include <algorithm>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "shlwapi.lib")

// Log to %TEMP%\DiscoUninstaller.log (append)
void CleanupTool::Log(const std::wstring& msg) {
    wchar_t tempPath[MAX_PATH] = {};
    if (GetTempPathW(MAX_PATH, tempPath) == 0) return;

    std::wstring logPath = std::wstring(tempPath) + L"DiscoUninstaller.log";

    SYSTEMTIME st = {};
    GetLocalTime(&st);

    FILE* f = nullptr;
    if (_wfopen_s(&f, logPath.c_str(), L"a,ccs=UTF-8") == 0 && f) {
        fwprintf(f, L"[%04d-%02d-%02d %02d:%02d:%02d] %s\n",
                 st.wYear, st.wMonth, st.wDay,
                 st.wHour, st.wMinute, st.wSecond,
                 msg.c_str());
        fclose(f);
    }
}

bool CleanupTool::WaitForParentExit(DWORD parentPid, DWORD timeoutMs) {
    Log(L"Waiting for parent process (PID " + std::to_wstring(parentPid) + L") to exit...");

    HANDLE hParent = OpenProcess(SYNCHRONIZE, FALSE, parentPid);
    if (!hParent) {
        Log(L"Warning: could not open parent process handle (pid=" + std::to_wstring(parentPid) + L")");
        return true; // Assume it's already exited
    }

    DWORD waitResult = WaitForSingleObject(hParent, timeoutMs);
    CloseHandle(hParent);

    if (waitResult == WAIT_OBJECT_0) {
        Log(L"Parent process exited");
        return true;
    } else {
        Log(L"Warning: wait timed out after " + std::to_wstring(timeoutMs) + L" ms");
        return false;
    }
}

// Returns true if 'path' is safe to recursively delete.
// Rejects empty paths, relative paths, drive roots, and known system directories.
static bool IsPathSafeToDelete(const std::wstring& path, std::wstring& outReason) {
    if (path.empty()) {
        outReason = L"Path is empty";
        return false;
    }

    // Normalize: convert forward slashes, strip trailing separators.
    std::wstring norm = path;
    for (auto& c : norm) { if (c == L'/') c = L'\\'; }
    while (norm.size() > 3 && norm.back() == L'\\') norm.pop_back();

    // Must be an absolute drive-letter path (X:\...).
    if (norm.size() < 3 || norm[1] != L':' || norm[2] != L'\\') {
        outReason = L"Path is not an absolute drive-letter path";
        return false;
    }

    // Count path components after the drive root (e.g., C:\).
    // Require at least two components: C:\parent\name
    int depth = 0;
    bool inComp = false;
    for (size_t i = 3; i < norm.size(); ++i) {
        if (norm[i] == L'\\') { inComp = false; }
        else if (!inComp)     { inComp = true; ++depth; }
    }
    if (depth < 2) {
        outReason = L"Path is too shallow to be an installation directory "
                    L"(must be at least two levels below the drive root)";
        return false;
    }

    // Case-insensitive prefix check: is norm equal to or inside sysDir?
    auto IsOrUnder = [&](const std::wstring& sysDir) -> bool {
        if (norm.size() < sysDir.size()) return false;
        if (_wcsnicmp(norm.c_str(), sysDir.c_str(), sysDir.size()) != 0) return false;
        if (norm.size() == sysDir.size()) return true;
        return norm[sysDir.size()] == L'\\';
    };

    auto CheckDir = [&](UINT csidl, const wchar_t* label) -> bool {
        wchar_t buf[MAX_PATH] = {};
        if (GetWindowsDirectoryW(buf, MAX_PATH) == 0) return false; // wrong csidl usage below
        (void)csidl; (void)label;
        return false;
    };
    (void)CheckDir; // replaced below with direct WinAPI calls

    // Windows directory (e.g., C:\Windows)
    {
        wchar_t buf[MAX_PATH] = {};
        if (GetWindowsDirectoryW(buf, MAX_PATH) > 0) {
            std::wstring wd(buf);
            while (!wd.empty() && wd.back() == L'\\') wd.pop_back();
            if (IsOrUnder(wd)) {
                outReason = L"Path is inside the Windows directory (" + wd + L")";
                return false;
            }
        }
    }

    // System32 directory
    {
        wchar_t buf[MAX_PATH] = {};
        if (GetSystemDirectoryW(buf, MAX_PATH) > 0) {
            std::wstring sd(buf);
            while (!sd.empty() && sd.back() == L'\\') sd.pop_back();
            if (IsOrUnder(sd)) {
                outReason = L"Path is inside the System directory (" + sd + L")";
                return false;
            }
        }
    }

    // Program Files roots (the base directories themselves, not sub-dirs)
    for (auto envVar : { L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432" }) {
        wchar_t buf[MAX_PATH] = {};
        DWORD len = GetEnvironmentVariableW(envVar, buf, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            std::wstring pf(buf, len);
            while (!pf.empty() && pf.back() == L'\\') pf.pop_back();
            // Reject the Program Files root itself but allow sub-directories.
            if (_wcsicmp(norm.c_str(), pf.c_str()) == 0) {
                outReason = std::wstring(L"Path is the Program Files root directory (") + pf + L")";
                return false;
            }
        }
    }

    return true;
}

bool CleanupTool::DeleteInstallDir(const std::wstring& path) {
    // Boundary check: refuse to delete unsafe or system paths.
    std::wstring unsafeReason;
    if (!IsPathSafeToDelete(path, unsafeReason)) {
        Log(L"ERROR: Refusing to delete unsafe path '" + path + L"': " + unsafeReason);
        std::wstring msg =
            L"The uninstaller was given an unsafe path and cannot proceed.\n\n"
            L"Path: " + path + L"\n"
            L"Reason: " + unsafeReason + L"\n\n"
            L"Please remove the Disco installation directory manually.";
        MessageBoxW(nullptr, msg.c_str(),
                    L"Disco Cleanup \u2014 Path Safety Error",
                    MB_OK | MB_ICONERROR);
        return false;
    }

    if (path.empty() || !PathFileExistsW(path.c_str())) {
        Log(L"Install directory not found (already removed): " + path);
        return true;
    }

    Log(L"Attempting to remove install directory: " + path);

    for (int attempt = 1; attempt <= 5; ++attempt) {
        std::wstring from = path + L'\0';
        SHFILEOPSTRUCTW op = {};
        op.wFunc = FO_DELETE;
        op.pFrom = from.c_str();
        op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;

        int result = SHFileOperationW(&op);

        if (result == 0 && !PathFileExistsW(path.c_str())) {
            Log(L"Install directory removed on attempt " + std::to_wstring(attempt));
            return true;
        } else {
            Log(L"Attempt " + std::to_wstring(attempt) + L" failed (SHFileOp code=" + std::to_wstring(result) + L")");
            if (attempt < 5) Sleep(1000);
        }
    }

    Log(L"ERROR: could not remove install directory after 5 attempts: " + path);
    return false;
}

bool CleanupTool::ParseCommandLine(Options& outOptions, std::wstring& outError) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) {
        outError = L"Failed to parse command line";
        return false;
    }

    bool foundCleanup = false;
    for (int i = 1; i + 2 < argc; ++i) {
        std::wstring arg(argv[i]);
        std::transform(arg.begin(), arg.end(), arg.begin(), ::towupper);
        if (arg == L"/CLEANUP") {
            try {
                outOptions.parentPid = static_cast<DWORD>(std::stoul(std::wstring(argv[i + 1])));
                outOptions.installDir = argv[i + 2];
                foundCleanup = true;
            } catch (...) {
                outError = L"Invalid /CLEANUP arguments";
                foundCleanup = false;
            }
            break;
        }
    }

    LocalFree(argv);
    if (!foundCleanup) {
        outError = L"Missing /CLEANUP <parentPid> \"<installDir>\" arguments";
        return false;
    }

    if (outOptions.installDir.empty()) {
        outError = L"Install directory cannot be empty";
        return false;
    }

    return true;
}

int CleanupTool::Run(const Options& options) {
    Log(L"=== Disco Cleanup Tool Started ===");
    Log(L"Parent PID  : " + std::to_wstring(options.parentPid));
    Log(L"Install dir : " + options.installDir);

    // Step 1: Wait for parent to exit
    WaitForParentExit(options.parentPid, 15000);

    // Step 2: Brief wait to release file handles
    Sleep(500);

    // Step 3: Delete directory
    bool success = DeleteInstallDir(options.installDir);

    Log(success
        ? L"=== Disco Cleanup Tool Complete ==="
        : L"=== Disco Cleanup Tool Failed ===");

    if (!success) {
        // Show error to user
        std::wstring msg = L"Disco Flight Assistant uninstall cleanup failed.\n\n"
                           L"The installation directory could not be removed and may still contain files.\n"
                           L"You may need to delete the directory manually:\n\n"
                           + options.installDir + L"\n\n"
                           L"Check %TEMP%\\DiscoUninstaller.log for details.";
        MessageBoxW(nullptr, msg.c_str(), L"Disco Cleanup Failed", MB_OK | MB_ICONERROR);
        return 1;
    }

    return 0;
}

// Entry point
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    CleanupTool::Options options;
    std::wstring error;

    if (!CleanupTool::ParseCommandLine(options, error)) {
        MessageBoxW(nullptr, error.c_str(), L"Disco Cleanup Tool - Invalid Arguments", MB_OK | MB_ICONERROR);
        return 1;
    }

    return CleanupTool::Run(options);
}
