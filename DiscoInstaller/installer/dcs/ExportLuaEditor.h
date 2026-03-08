#pragma once

#include <string>

// Forward declaration
class InstallLogger;

// ============================================================================
// ExportLuaEditor - Read, modify, and validate DCS Export.lua safely
// ============================================================================

class ExportLuaEditor {
public:
    explicit ExportLuaEditor(InstallLogger& logger);

    enum class FileState {
        DoesNotExist,
        ExistsNoDiscoEntry,
        ExistsWithDiscoEntry,
        ExistsCorrupted
    };

    // Analyze the current state of an export.lua file
    FileState Analyze(const std::wstring& exportLuaPath);

    // Returns the backup path created
    std::wstring BackupFile(const std::wstring& exportLuaPath);

    // Installs Disco integration:
    //   - Creates file if DoesNotExist
    //   - Appends if ExistsNoDiscoEntry
    //   - Replaces entry if ExistsWithDiscoEntry
    // Returns false on failure; caller must restore backup
    bool Install(const std::wstring& exportLuaPath,
                 const std::wstring& discoInstallPath,
                 const std::wstring& discoVersion);

    // Removes Disco entry; preserves all other content
    bool Remove(const std::wstring& exportLuaPath);

    // Checks that the file has valid Lua syntax (basic heuristic check)
    bool ValidateLuaSyntax(const std::wstring& exportLuaPath);

private:
    InstallLogger& m_logger;

    // The sentinel comment that marks Disco's section
    // Must be unique and stable across versions
    static const wchar_t* DISCO_SECTION_BEGIN;  // L"-- [BEGIN] Disco Flight Assistant"
    static const wchar_t* DISCO_SECTION_END;    // L"-- [END] Disco Flight Assistant"

    std::wstring GenerateDiscoEntry(const std::wstring& installPath,
                                    const std::wstring& version);
    bool FindDiscoSection(const std::wstring& content,
                          size_t& outBeginPos, size_t& outEndPos);
};
