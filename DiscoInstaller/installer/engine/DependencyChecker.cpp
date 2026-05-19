#include "DependencyChecker.h"
#include <windows.h>

// VC++ 2015-2022 Redistributable registers under:
// HKLM\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64
// with a DWORD value "Installed" == 1.
// The same key is written by all VC++ 2015–2022 bundles (same runtime).
DependencyChecker::VCRedistInfo DependencyChecker::CheckVCRedist2019x64() {
    VCRedistInfo info;

    const wchar_t* keyPath =
        L"SOFTWARE\\Microsoft\\VisualStudio\\14.0\\VC\\Runtimes\\x64";

    HKEY hKey = nullptr;
    LONG result = RegOpenKeyExW(HKEY_LOCAL_MACHINE, keyPath, 0,
                                KEY_READ | KEY_WOW64_64KEY, &hKey);
    if (result != ERROR_SUCCESS) {
        return info; // Not installed
    }

    // Check Installed DWORD == 1
    DWORD installed = 0;
    DWORD dataSize = sizeof(DWORD);
    result = RegQueryValueExW(hKey, L"Installed", nullptr, nullptr,
                              reinterpret_cast<LPBYTE>(&installed), &dataSize);
    if (result != ERROR_SUCCESS || installed != 1) {
        RegCloseKey(hKey);
        return info;
    }

    info.found = true;

    // Read Version string if present
    DWORD type = 0;
    DWORD verSize = 0;
    if (RegQueryValueExW(hKey, L"Version", nullptr, &type, nullptr, &verSize) == ERROR_SUCCESS
        && type == REG_SZ && verSize > 0) {
        std::wstring verBuf;
        verBuf.resize(verSize / sizeof(wchar_t));
        if (RegQueryValueExW(hKey, L"Version", nullptr, nullptr,
                             reinterpret_cast<LPBYTE>(verBuf.data()), &verSize) == ERROR_SUCCESS) {
            if (!verBuf.empty() && verBuf.back() == L'\0') {
                verBuf.pop_back();
            }
            info.version = verBuf;
        }
    }

    RegCloseKey(hKey);
    return info;
}

bool DependencyChecker::InstallBundledVCRedist(const std::wstring& redistExePath) {
    // Run the bundled vc_redist.x64.exe silently.
    // /install /quiet /norestart — standard flags for all VS redistributables.
    std::wstring cmdLine = L"\"" + redistExePath + L"\" /install /quiet /norestart";

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};

    if (!CreateProcessW(nullptr, &cmdLine[0], nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }

    // Wait up to 5 minutes for the installer to finish
    DWORD waitResult = WaitForSingleObject(pi.hProcess, 5 * 60 * 1000);
    DWORD exitCode = 1;
    if (waitResult == WAIT_OBJECT_0) {
        GetExitCodeProcess(pi.hProcess, &exitCode);
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    // Exit code 0 = success, 3010 = success but reboot required
    return (exitCode == 0 || exitCode == 3010);
}
