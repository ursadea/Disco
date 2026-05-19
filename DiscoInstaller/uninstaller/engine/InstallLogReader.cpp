#include "InstallLogReader.h"
#include <windows.h>

namespace {
    bool GetInstallPathFromRegistry(std::wstring& outPath) {
        HKEY hKey = nullptr;
        LONG result = RegOpenKeyExW(HKEY_LOCAL_MACHINE,
            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DiscoFlightAssistant",
            0, KEY_READ, &hKey);

        if (result != ERROR_SUCCESS) {
            result = RegOpenKeyExW(HKEY_CURRENT_USER,
                L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\DiscoFlightAssistant",
                0, KEY_READ, &hKey);
        }

        if (result != ERROR_SUCCESS) {
            return false;
        }

        wchar_t installPath[MAX_PATH] = {};
        DWORD dataSize = sizeof(installPath);
        DWORD type = 0;
        result = RegQueryValueExW(hKey, L"InstallLocation", nullptr, &type,
            reinterpret_cast<LPBYTE>(installPath), &dataSize);

        RegCloseKey(hKey);

        if (result == ERROR_SUCCESS && type == REG_SZ && installPath[0] != L'\0') {
            outPath = installPath;
            return true;
        }

        return false;
    }
}

bool InstallLogReader::Read(const std::wstring& logPath, InstallLogger::InstallRecord& outRecord) {
    outRecord = InstallLogger::ReadLogFile(logPath);

    if (outRecord.installDir.empty() && outRecord.installedFiles.empty()) {
        if (GetInstallPathFromRegistry(outRecord.installDir)) {
            outRecord.version = L"unknown";
            outRecord.installDate = L"unknown";
            return true;
        }
        return false;
    }

    return true;
}
