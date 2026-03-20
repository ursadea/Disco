#include "UninstallerApp.h"
#include "gui/UninstallDialog.h"
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <vector>
#include <wx/msgdlg.h>
#include <algorithm>
#include <stdio.h>
#include <string>

#pragma comment(lib, "shlwapi.lib")

wxIMPLEMENT_APP(UninstallerApp);

// ============================================================================
// /FINALCLEANUP mode helpers — plain-text log, no InstallLogger dependency
// ============================================================================

static void FinalCleanupLog(const std::wstring& msg) {
    wchar_t tempPath[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempPath);
    std::wstring logPath = std::wstring(tempPath) + L"DiscoFinalCleanup.log";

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

bool UninstallerApp::OnInit() {
    // /FINALCLEANUP mode: running as the temp cleanup copy from %TEMP%.
    // Perform directory deletion silently and exit; no UI or COM needed here.
    std::wstring installDir;
    DWORD parentPid = 0;
    if (ParseFinalCleanupArgs(installDir, parentPid)) {
        RunFinalCleanup(parentPid, installDir);
        return false;
    }

    // Initialize COM for the normal uninstall UI
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) {
        wxMessageBox(L"Failed to initialize COM.", L"Fatal Error",
                     wxOK | wxICON_ERROR);
        return false;
    }

    // Find install log
    std::wstring logPath = FindInstallLog();

    if (logPath.empty()) {
        wxMessageBox(
            L"Could not find Disco Flight Assistant installation log.\n\n"
            L"The application may not be installed, or the installation is corrupted.",
            L"Disco Flight Assistant Uninstaller",
            wxOK | wxICON_ERROR);
        return false;
    }

    // Create and show uninstall dialog
    UninstallDialog* dialog = new UninstallDialog(nullptr, logPath);
    int result = dialog->ShowModal();
    dialog->Destroy();

    return false; // Return false = no main window loop; dialog was the whole app
}

int UninstallerApp::OnExit() {
    CoUninitialize();
    return 0;
}

std::wstring UninstallerApp::FindInstallLog() {
    // Try to find install_log.json in common locations

    // 1. Check registry for install path
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, 
        L"SOFTWARE\\Disco Flight Assistant", 
        0, KEY_READ | KEY_WOW64_64KEY, &hKey) == ERROR_SUCCESS) {

        // Query the value size first to avoid a fixed-buffer overrun
        DWORD dataSize = 0;
        DWORD dataType = 0;
        if (RegQueryValueExW(hKey, L"InstallPath", nullptr, &dataType,
                             nullptr, &dataSize) == ERROR_SUCCESS && dataType == REG_SZ) {

            std::vector<wchar_t> installPathBuf(dataSize / sizeof(wchar_t) + 1, L'\0');
            if (RegQueryValueExW(hKey, L"InstallPath", nullptr, &dataType,
                    reinterpret_cast<LPBYTE>(installPathBuf.data()), &dataSize) == ERROR_SUCCESS) {

                RegCloseKey(hKey);

                std::wstring logPath = installPathBuf.data();
                logPath += L"\\bin\\logs\\install_log.json";
                if (PathFileExistsW(logPath.c_str())) {
                    return logPath;
                }
            } else {
                RegCloseKey(hKey);
            }
        } else {
            RegCloseKey(hKey);
        }
    }

    // 2. Check default install location
    std::wstring defaultPath = L"C:\\Program Files\\Disco Flight Assistant\\bin\\logs\\install_log.json";
    if (PathFileExistsW(defaultPath.c_str())) {
        return defaultPath;
    }

    // 3. Check same directory as uninstaller
    wchar_t exePath[MAX_PATH];
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    std::wstring exeDir(exePath);
    size_t lastSlash = exeDir.find_last_of(L'\\');
    if (lastSlash != std::wstring::npos) {
        exeDir = exeDir.substr(0, lastSlash);
        std::wstring logPath = exeDir + L"\\bin\\logs\\install_log.json";
        if (PathFileExistsW(logPath.c_str())) {
            return logPath;
        }
    }

    return L""; // Not found
}

bool UninstallerApp::ParseFinalCleanupArgs(std::wstring& outInstallDir, DWORD& outParentPid) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return false;

    bool found = false;
    // Need argv[i], argv[i+1], argv[i+2], so require i+2 < argc
    for (int i = 1; i + 2 < argc; ++i) {
        std::wstring argUpper(argv[i]);
        std::transform(argUpper.begin(), argUpper.end(), argUpper.begin(), ::towupper);

        if (argUpper == L"/FINALCLEANUP") {
            try {
                outParentPid  = static_cast<DWORD>(std::stoul(std::wstring(argv[i + 1])));
                outInstallDir = argv[i + 2];
                found = true;
            } catch (...) {}
            break;
        }
    }

    LocalFree(argv);
    return found;
}

void UninstallerApp::RunFinalCleanup(DWORD parentPid, const std::wstring& installDir) {
    FinalCleanupLog(L"=== Disco Final Cleanup Started ===");
    FinalCleanupLog(L"Parent PID  : " + std::to_wstring(parentPid));
    FinalCleanupLog(L"Install dir : " + installDir);

    // Step 1: Wait for the main uninstaller UI process to fully exit
    HANDLE hParent = OpenProcess(SYNCHRONIZE, FALSE, parentPid);
    if (hParent) {
        FinalCleanupLog(L"Waiting for parent process to exit (timeout 15s)...");
        DWORD waitResult = WaitForSingleObject(hParent, 15000);
        CloseHandle(hParent);
        FinalCleanupLog(waitResult == WAIT_OBJECT_0
            ? L"Parent process exited cleanly"
            : L"Warning: wait timed out — proceeding anyway");
    } else {
        FinalCleanupLog(L"Warning: could not open parent process handle (pid="
                        + std::to_wstring(parentPid) + L"); it may have already exited");
    }

    // Step 2: Brief additional wait to ensure Windows has released all file handles
    Sleep(500);

    // Step 3: Delete the install directory with up to 5 retry attempts
    bool removed = false;
    if (installDir.empty() || !PathFileExistsW(installDir.c_str())) {
        FinalCleanupLog(L"Install directory not found (already removed): " + installDir);
        removed = true;
    } else {
        for (int attempt = 1; attempt <= 5 && !removed; ++attempt) {
            std::wstring from = installDir + L'\0';
            SHFILEOPSTRUCTW op = {};
            op.wFunc  = FO_DELETE;
            op.pFrom  = from.c_str();
            op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
            int result = SHFileOperationW(&op);

            if (result == 0 && !PathFileExistsW(installDir.c_str())) {
                FinalCleanupLog(L"Install directory removed on attempt "
                                + std::to_wstring(attempt));
                removed = true;
            } else {
                FinalCleanupLog(L"Attempt " + std::to_wstring(attempt)
                                + L" failed (SHFileOp code=" + std::to_wstring(result) + L")");
                if (attempt < 5) Sleep(1000);
            }
        }

        if (!removed) {
            FinalCleanupLog(L"ERROR: could not remove install directory after 5 attempts: "
                            + installDir);
        }
    }

    // Step 4: Schedule self-deletion at next reboot (%TEMP% is managed by Windows)
    wchar_t selfPath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
    if (MoveFileExW(selfPath, nullptr, MOVEFILE_DELAY_UNTIL_REBOOT)) {
        FinalCleanupLog(L"Cleanup exe scheduled for deletion at next reboot: "
                        + std::wstring(selfPath));
    }

    FinalCleanupLog(removed
        ? L"=== Disco Final Cleanup Complete ==="
        : L"=== Disco Final Cleanup Failed ===");
}
