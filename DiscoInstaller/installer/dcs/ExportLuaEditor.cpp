#include "ExportLuaEditor.h"
#include "logging/InstallLogger.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <windows.h>
#include <shlwapi.h>

// ============================================================================
// UTF-8 ↔ wide string helpers
// ============================================================================

static std::string WideToUtf8(const std::wstring& wide) {
    if (wide.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string result(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &result[0], len, nullptr, nullptr);
    return result;
}

static std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    if (len <= 0) return {};
    std::wstring result(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &result[0], len);
    return result;
}

// Read a file as a wide string, handling UTF-8 (with or without BOM).
static bool ReadFileAsWide(const std::wstring& path, std::wstring& out) {
    std::ifstream f(WideToUtf8(path), std::ios::binary);
    if (!f.is_open()) return false;
    std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    f.close();
    // Strip UTF-8 BOM if present
    if (bytes.size() >= 3 &&
        static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB &&
        static_cast<unsigned char>(bytes[2]) == 0xBF) {
        bytes.erase(0, 3);
    }
    out = Utf8ToWide(bytes);
    return true;
}

// Write a wide string to a file as UTF-8 (no BOM).
static bool WriteFileAsUtf8(const std::wstring& path, const std::wstring& content) {
    std::string utf8 = WideToUtf8(content);
    std::ofstream f(WideToUtf8(path), std::ios::binary);
    if (!f.is_open()) return false;
    f.write(utf8.c_str(), static_cast<std::streamsize>(utf8.size()));
    return f.good();
}

const wchar_t* ExportLuaEditor::DISCO_SECTION_BEGIN = L"-- [BEGIN] Disco Flight Assistant";
const wchar_t* ExportLuaEditor::DISCO_SECTION_END   = L"-- [END] Disco Flight Assistant";

ExportLuaEditor::ExportLuaEditor(InstallLogger& logger)
    : m_logger(logger) {
}

ExportLuaEditor::FileState ExportLuaEditor::Analyze(const std::wstring& exportLuaPath) {
    if (!PathFileExistsW(exportLuaPath.c_str())) {
        return FileState::DoesNotExist;
    }

    std::wstring content;
    if (!ReadFileAsWide(exportLuaPath, content)) {
        m_logger.LogError(L"Failed to open Export.lua for analysis: " + exportLuaPath);
        return FileState::ExistsCorrupted;
    }

    if (content.find(DISCO_SECTION_BEGIN) != std::wstring::npos) {
        if (content.find(DISCO_SECTION_END) != std::wstring::npos) {
            return FileState::ExistsWithDiscoEntry;
        } else {
            m_logger.LogError(L"Export.lua has BEGIN marker but no END marker - corrupted");
            return FileState::ExistsCorrupted;
        }
    }

    return FileState::ExistsNoDiscoEntry;
}

std::wstring ExportLuaEditor::BackupFile(const std::wstring& exportLuaPath) {
    if (!PathFileExistsW(exportLuaPath.c_str())) {
        m_logger.LogError(L"Cannot backup non-existent file: " + exportLuaPath);
        return L"";
    }

    // Generate timestamp suffix
    SYSTEMTIME st;
    GetLocalTime(&st);

    std::wstringstream timestamp;
    timestamp << L".bak."
              << std::setfill(L'0') << std::setw(4) << st.wYear
              << std::setw(2) << st.wMonth
              << std::setw(2) << st.wDay
              << L"_"
              << std::setw(2) << st.wHour
              << std::setw(2) << st.wMinute
              << std::setw(2) << st.wSecond;

    std::wstring backupPath = exportLuaPath + timestamp.str();

    // Copy file to backup
    if (!CopyFileW(exportLuaPath.c_str(), backupPath.c_str(), FALSE)) {
        m_logger.LogError(L"Failed to create Export.lua backup: " + backupPath);
        return L"";
    }

    m_logger.Log(L"Created Export.lua backup: " + backupPath);
    return backupPath;
}

bool ExportLuaEditor::Install(const std::wstring& exportLuaPath,
                               const std::wstring& discoInstallPath,
                               const std::wstring& discoVersion) {
    FileState state = Analyze(exportLuaPath);
    std::wstring entry = GenerateDiscoEntry(discoInstallPath, discoVersion);

    if (state == FileState::DoesNotExist) {
        // Create Scripts directory if it doesn't exist
        size_t lastSlash = exportLuaPath.find_last_of(L'\\');
        if (lastSlash != std::wstring::npos) {
            std::wstring scriptsDir = exportLuaPath.substr(0, lastSlash);
            CreateDirectoryW(scriptsDir.c_str(), nullptr);
        }

        std::wstring newContent = L"-- DCS World Export.lua\n"
                                  L"-- Created by Disco Flight Assistant installer\n"
                                  L"\n" + entry;
        if (!WriteFileAsUtf8(exportLuaPath, newContent)) {
            m_logger.LogError(L"Failed to create Export.lua: " + exportLuaPath);
            return false;
        }

        m_logger.Log(L"Created new Export.lua with Disco entry");
        return ValidateLuaSyntax(exportLuaPath);
    }

    if (state == FileState::ExistsNoDiscoEntry) {
        std::wstring content;
        if (!ReadFileAsWide(exportLuaPath, content)) {
            m_logger.LogError(L"Failed to open Export.lua for appending: " + exportLuaPath);
            return false;
        }

        if (!content.empty() && content.back() != L'\n') content += L'\n';
        content += L'\n';
        content += entry;

        if (!WriteFileAsUtf8(exportLuaPath, content)) {
            m_logger.LogError(L"Failed to write Export.lua: " + exportLuaPath);
            return false;
        }

        m_logger.Log(L"Appended Disco entry to existing Export.lua");
        return ValidateLuaSyntax(exportLuaPath);
    }

    if (state == FileState::ExistsWithDiscoEntry) {
        std::wstring content;
        if (!ReadFileAsWide(exportLuaPath, content)) {
            m_logger.LogError(L"Failed to open Export.lua for updating: " + exportLuaPath);
            return false;
        }

        size_t beginPos, endPos;
        if (!FindDiscoSection(content, beginPos, endPos)) {
            m_logger.LogError(L"Failed to locate Disco section markers");
            return false;
        }

        content.replace(beginPos, endPos - beginPos, entry);

        if (!WriteFileAsUtf8(exportLuaPath, content)) {
            m_logger.LogError(L"Failed to write updated Export.lua: " + exportLuaPath);
            return false;
        }

        m_logger.Log(L"Updated existing Disco entry in Export.lua");
        return ValidateLuaSyntax(exportLuaPath);
    }

    // ExistsCorrupted
    m_logger.LogError(L"Export.lua is corrupted - cannot safely modify");
    return false;
}

bool ExportLuaEditor::Remove(const std::wstring& exportLuaPath) {
    FileState state = Analyze(exportLuaPath);

    if (state == FileState::DoesNotExist) {
        m_logger.Log(L"Export.lua does not exist - nothing to remove");
        return true;
    }

    if (state == FileState::ExistsNoDiscoEntry) {
        m_logger.Log(L"Export.lua has no Disco entry - nothing to remove");
        return true;
    }

    if (state == FileState::ExistsCorrupted) {
        m_logger.LogError(L"Export.lua is corrupted - cannot safely remove Disco entry");
        return false;
    }

    // Read existing content
    std::wstring content;
    if (!ReadFileAsWide(exportLuaPath, content)) {
        m_logger.LogError(L"Failed to open Export.lua for removal: " + exportLuaPath);
        return false;
    }

    // Find Disco section
    size_t beginPos, endPos;
    if (!FindDiscoSection(content, beginPos, endPos)) {
        m_logger.LogError(L"Failed to locate Disco section for removal");
        return false;
    }

    content.erase(beginPos, endPos - beginPos);

    // Collapse excessive blank lines
    size_t pos = 0;
    while ((pos = content.find(L"\n\n\n", pos)) != std::wstring::npos) {
        content.replace(pos, 3, L"\n\n");
    }

    if (!WriteFileAsUtf8(exportLuaPath, content)) {
        m_logger.LogError(L"Failed to write Export.lua after removal: " + exportLuaPath);
        return false;
    }

    m_logger.Log(L"Removed Disco entry from Export.lua");
    return ValidateLuaSyntax(exportLuaPath);
}

bool ExportLuaEditor::ValidateLuaSyntax(const std::wstring& exportLuaPath) {
    std::wstring content;
    if (!ReadFileAsWide(exportLuaPath, content)) {
        m_logger.LogError(L"Failed to open Export.lua for validation: " + exportLuaPath);
        return false;
    }

    // Rule 1: If Disco entry exists, verify sentinel markers match
    bool hasBegin = content.find(DISCO_SECTION_BEGIN) != std::wstring::npos;
    bool hasEnd   = content.find(DISCO_SECTION_END)   != std::wstring::npos;

    if (hasBegin != hasEnd) {
        m_logger.LogError(L"Mismatched Disco section sentinels in Export.lua");
        return false;
    }

    // Rule 2: If Disco entry exists, verify pcall wrapper is present
    if (hasBegin) {
        if (content.find(L"pcall") == std::wstring::npos) {
            m_logger.LogError(L"Disco entry is malformed (missing pcall)");
            return false;
        }
    }

    // Rule 3: Check for obviously broken long strings
    size_t pos = 0;
    int longStringDepth = 0;
    while (pos < content.length()) {
        if (pos + 1 < content.length() && content[pos] == L'[' && content[pos + 1] == L'[') {
            longStringDepth++;
            pos += 2;
        } else if (pos + 1 < content.length() && content[pos] == L']' && content[pos + 1] == L']') {
            longStringDepth--;
            pos += 2;
        } else {
            pos++;
        }
    }

    if (longStringDepth != 0) {
        m_logger.LogError(L"Unmatched [[ or ]] in Export.lua");
        return false;
    }

    // Rule 4: File should not be completely empty (unless it was empty before we modified it)
    if (content.empty()) {
        m_logger.LogError(L"Export.lua is empty after modification");
        return false;
    }

    m_logger.Log(L"Export.lua validation passed");
    return true;
}

std::wstring ExportLuaEditor::GenerateDiscoEntry(const std::wstring& /*installPath*/,
                                                  const std::wstring& /*version*/) {
    // Build the exact entry format.
    // The first line MUST start with exactly DISCO_SECTION_BEGIN so that
    // Analyze() / FindDiscoSection() can find it on subsequent installs.
    // Uses lfs.writedir() so the path resolves correctly regardless of
    // where Disco is installed or which DCS variant (release/openbeta) is used.
    std::wstringstream entry;
    entry << DISCO_SECTION_BEGIN << L"\n";
    entry << L"local discoOk, discoErr = pcall(function()\n";
    entry << L"    local lfs = require(\"lfs\")\n";
    entry << L"    dofile(lfs.writedir() .. \"Scripts\\\\Disco\\\\DiscoExport.lua\")\n";
    entry << L"end)\n";
    entry << L"if not discoOk then\n";
    entry << L"    log.write(\"DISCO\", log.ERROR,\n";
    entry << L"        \"DiscoExport.lua failed to load: \" .. tostring(discoErr))\n";
    entry << L"end\n";
    entry << L"local discoIOOk, discoIOErr = pcall(function()\n";
    entry << L"    local lfs = require(\"lfs\")\n";
    entry << L"    dofile(lfs.writedir() .. \"Scripts\\\\DiscoIO\\\\DiscoIOShim.lua\")\n";
    entry << L"end)\n";
    entry << L"if not discoIOOk then\n";
    entry << L"    log.write(\"DISCO-IO\", log.ERROR,\n";
    entry << L"        \"DiscoIOShim.lua failed to load: \" .. tostring(discoIOErr))\n";
    entry << L"end\n";
    entry << DISCO_SECTION_END << L"\n";

    return entry.str();
}

bool ExportLuaEditor::FindDiscoSection(const std::wstring& content,
                                       size_t& outBeginPos, size_t& outEndPos) {
    // Find BEGIN marker
    outBeginPos = content.find(DISCO_SECTION_BEGIN);
    if (outBeginPos == std::wstring::npos) {
        return false;
    }

    // Find END marker
    outEndPos = content.find(DISCO_SECTION_END, outBeginPos);
    if (outEndPos == std::wstring::npos) {
        return false;
    }

    // Move to start of BEGIN line (find previous newline or start of string)
    while (outBeginPos > 0 && content[outBeginPos - 1] != L'\n') {
        outBeginPos--;
    }

    // Move to end of END line (find next newline or end of string)
    outEndPos += wcslen(DISCO_SECTION_END);
    while (outEndPos < content.length() && content[outEndPos] != L'\n') {
        outEndPos++;
    }
    if (outEndPos < content.length()) {
        outEndPos++; // Include the newline
    }

    return true;
}
