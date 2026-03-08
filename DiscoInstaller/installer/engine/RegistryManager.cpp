#include "RegistryManager.h"
#include <vector>

// Helper to get registry access flags for 64-bit view
constexpr REGSAM GetAccessFlags(REGSAM samDesired) {
    return samDesired | KEY_WOW64_64KEY;
}

bool RegistryManager::KeyExists(HKEY root, const std::wstring& subKey) {
    HKEY hKey = nullptr;
    LONG result = RegOpenKeyExW(root, subKey.c_str(), 0, GetAccessFlags(KEY_READ), &hKey);

    if (result == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true;
    }

    return false;
}

bool RegistryManager::ReadString(HKEY root, const std::wstring& subKey,
                                  const std::wstring& valueName, std::wstring& outValue) {
    HKEY hKey = nullptr;
    LONG result = RegOpenKeyExW(root, subKey.c_str(), 0, GetAccessFlags(KEY_READ), &hKey);

    if (result != ERROR_SUCCESS) {
        return false;
    }

    // Query the value size first
    DWORD dataType = 0;
    DWORD dataSize = 0;
    result = RegQueryValueExW(hKey, valueName.c_str(), nullptr, &dataType, nullptr, &dataSize);

    if (result != ERROR_SUCCESS || (dataType != REG_SZ && dataType != REG_EXPAND_SZ)) {
        RegCloseKey(hKey);
        return false;
    }

    // Allocate buffer and read the value
    std::vector<wchar_t> buffer(dataSize / sizeof(wchar_t) + 1, 0);
    result = RegQueryValueExW(hKey, valueName.c_str(), nullptr, &dataType, 
                               reinterpret_cast<LPBYTE>(buffer.data()), &dataSize);

    RegCloseKey(hKey);

    if (result != ERROR_SUCCESS) {
        return false;
    }

    outValue = buffer.data();

    // Expand environment variables if REG_EXPAND_SZ
    if (dataType == REG_EXPAND_SZ) {
        wchar_t expanded[MAX_PATH * 2];
        DWORD expandedSize = ExpandEnvironmentStringsW(outValue.c_str(), expanded, 
                                                        sizeof(expanded) / sizeof(wchar_t));
        if (expandedSize > 0 && expandedSize <= (sizeof(expanded) / sizeof(wchar_t))) {
            outValue = expanded;
        }
    }

    return true;
}

bool RegistryManager::ReadDword(HKEY root, const std::wstring& subKey,
                                 const std::wstring& valueName, DWORD& outValue) {
    HKEY hKey = nullptr;
    LONG result = RegOpenKeyExW(root, subKey.c_str(), 0, GetAccessFlags(KEY_READ), &hKey);

    if (result != ERROR_SUCCESS) {
        return false;
    }

    DWORD dataType = 0;
    DWORD dataSize = sizeof(DWORD);
    result = RegQueryValueExW(hKey, valueName.c_str(), nullptr, &dataType,
                               reinterpret_cast<LPBYTE>(&outValue), &dataSize);

    RegCloseKey(hKey);

    if (result != ERROR_SUCCESS || dataType != REG_DWORD) {
        return false;
    }

    return true;
}

bool RegistryManager::WriteString(HKEY root, const std::wstring& subKey,
                                   const std::wstring& valueName, const std::wstring& value) {
    HKEY hKey = nullptr;
    LONG result = RegCreateKeyExW(root, subKey.c_str(), 0, nullptr, 0, 
                                   GetAccessFlags(KEY_WRITE), nullptr, &hKey, nullptr);

    if (result != ERROR_SUCCESS) {
        return false;
    }

    // Calculate size including null terminator
    DWORD dataSize = static_cast<DWORD>((value.length() + 1) * sizeof(wchar_t));
    result = RegSetValueExW(hKey, valueName.c_str(), 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(value.c_str()), dataSize);

    RegCloseKey(hKey);

    return (result == ERROR_SUCCESS);
}

bool RegistryManager::WriteDword(HKEY root, const std::wstring& subKey,
                                  const std::wstring& valueName, DWORD value) {
    HKEY hKey = nullptr;
    LONG result = RegCreateKeyExW(root, subKey.c_str(), 0, nullptr, 0,
                                   GetAccessFlags(KEY_WRITE), nullptr, &hKey, nullptr);

    if (result != ERROR_SUCCESS) {
        return false;
    }

    result = RegSetValueExW(hKey, valueName.c_str(), 0, REG_DWORD,
                            reinterpret_cast<const BYTE*>(&value), sizeof(DWORD));

    RegCloseKey(hKey);

    return (result == ERROR_SUCCESS);
}

bool RegistryManager::WriteMultiSz(HKEY root, const std::wstring& subKey,
                                    const std::wstring& valueName, 
                                    const std::vector<std::wstring>& values) {
    HKEY hKey = nullptr;
    LONG result = RegCreateKeyExW(root, subKey.c_str(), 0, nullptr, 0,
                                   GetAccessFlags(KEY_WRITE), nullptr, &hKey, nullptr);

    if (result != ERROR_SUCCESS) {
        return false;
    }

    // Build multi-sz buffer (double-null terminated)
    std::wstring buffer;
    for (const auto& str : values) {
        buffer += str;
        buffer += L'\0';
    }
    buffer += L'\0'; // Final null terminator

    DWORD dataSize = static_cast<DWORD>(buffer.size() * sizeof(wchar_t));
    result = RegSetValueExW(hKey, valueName.c_str(), 0, REG_MULTI_SZ,
                            reinterpret_cast<const BYTE*>(buffer.c_str()), dataSize);

    RegCloseKey(hKey);

    return (result == ERROR_SUCCESS);
}

bool RegistryManager::DeleteKey(HKEY root, const std::wstring& subKey) {
    // Use RegDeleteTreeW to recursively delete subkeys
    LONG result = RegDeleteTreeW(root, subKey.c_str());

    // ERROR_FILE_NOT_FOUND means key doesn't exist - that's success for deletion
    return (result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND);
}

bool RegistryManager::DeleteValue(HKEY root, const std::wstring& subKey,
                                   const std::wstring& valueName) {
    HKEY hKey = nullptr;
    LONG result = RegOpenKeyExW(root, subKey.c_str(), 0, GetAccessFlags(KEY_WRITE), &hKey);

    if (result != ERROR_SUCCESS) {
        return false;
    }

    result = RegDeleteValueW(hKey, valueName.c_str());
    RegCloseKey(hKey);

    // ERROR_FILE_NOT_FOUND means value doesn't exist - that's success for deletion
    return (result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND);
}

std::vector<std::wstring> RegistryManager::EnumerateSubKeys(HKEY root, const std::wstring& subKey) {
    std::vector<std::wstring> result;

    HKEY hKey = nullptr;
    LONG openResult = RegOpenKeyExW(root, subKey.c_str(), 0, GetAccessFlags(KEY_READ), &hKey);

    if (openResult != ERROR_SUCCESS) {
        return result;
    }

    // Query number of subkeys
    DWORD numSubKeys = 0;
    DWORD maxSubKeyLen = 0;
    LONG queryResult = RegQueryInfoKeyW(hKey, nullptr, nullptr, nullptr, &numSubKeys,
                                        &maxSubKeyLen, nullptr, nullptr, nullptr, 
                                        nullptr, nullptr, nullptr);

    if (queryResult != ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return result;
    }

    // Enumerate subkeys
    maxSubKeyLen++; // Include null terminator
    std::vector<wchar_t> nameBuffer(maxSubKeyLen);

    for (DWORD i = 0; i < numSubKeys; ++i) {
        DWORD nameSize = maxSubKeyLen;
        LONG enumResult = RegEnumKeyExW(hKey, i, nameBuffer.data(), &nameSize,
                                        nullptr, nullptr, nullptr, nullptr);

        if (enumResult == ERROR_SUCCESS) {
            result.push_back(std::wstring(nameBuffer.data(), nameSize));
        }
    }

    RegCloseKey(hKey);
    return result;
}
