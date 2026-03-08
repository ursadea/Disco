#pragma once

#include <string>

// ============================================================================
// ShortcutManager - Create and remove Windows shell shortcuts (.lnk files)
// ============================================================================

class ShortcutManager {
public:
    // Creates a .lnk file at linkPath pointing to targetPath
    static bool CreateShortcut(
        const std::wstring& linkPath,      // Full path to .lnk file to create
        const std::wstring& targetPath,    // Exe to point to
        const std::wstring& arguments,     // Command line args (may be empty)
        const std::wstring& workingDir,    // Working directory
        const std::wstring& description,   // Tooltip text
        const std::wstring& iconPath,      // Path to ico or exe for icon
        int iconIndex = 0
    );

    static bool DeleteShortcut(const std::wstring& linkPath);
};
