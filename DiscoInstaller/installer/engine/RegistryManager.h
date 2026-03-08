#pragma once

#include <windows.h>
#include <string>
#include <vector>

// ============================================================================
// RegistryManager - All registry operations with consistent error handling
// ============================================================================

class RegistryManager {
public:
    // Read operations
    static bool KeyExists(HKEY root, const std::wstring& subKey);
    static bool ReadString(HKEY root, const std::wstring& subKey,
                           const std::wstring& valueName, std::wstring& outValue);
    static bool ReadDword(HKEY root, const std::wstring& subKey,
                          const std::wstring& valueName, DWORD& outValue);

    // Write operations (installer)
    static bool WriteString(HKEY root, const std::wstring& subKey,
                            const std::wstring& valueName, const std::wstring& value);
    static bool WriteDword(HKEY root, const std::wstring& subKey,
                           const std::wstring& valueName, DWORD value);
    static bool WriteMultiSz(HKEY root, const std::wstring& subKey,
                             const std::wstring& valueName, const std::vector<std::wstring>& values);

    // Delete operations
    static bool DeleteKey(HKEY root, const std::wstring& subKey);
    static bool DeleteValue(HKEY root, const std::wstring& subKey,
                            const std::wstring& valueName);

    // Enumerate operations
    static std::vector<std::wstring> EnumerateSubKeys(HKEY root, const std::wstring& subKey);
};
