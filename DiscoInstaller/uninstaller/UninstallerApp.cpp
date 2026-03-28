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

bool UninstallerApp::OnInit() {
    // Abort early if running as 32-bit on 64-bit Windows (should never happen)
    if (sizeof(void*) != 8) {
        wxMessageBox(L"This uninstaller requires 64-bit Windows.\n\n"
                     L"Please obtain the 64-bit version of Disco Flight Assistant.",
                     L"Unsupported Architecture", wxOK | wxICON_ERROR);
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
