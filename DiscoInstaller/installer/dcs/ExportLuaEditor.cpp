#include "ExportLuaEditor.h"
#include "logging/InstallLogger.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <windows.h>
#include <shlwapi.h>

const wchar_t* ExportLuaEditor::DISCO_SECTION_BEGIN = L"-- [BEGIN] Disco Flight Assistant";
const wchar_t* ExportLuaEditor::DISCO_SECTION_END   = L"-- [END] Disco Flight Assistant";

ExportLuaEditor::ExportLuaEditor(InstallLogger& logger)
    : m_logger(logger) {
}

ExportLuaEditor::FileState ExportLuaEditor::Analyze(const std::wstring& exportLuaPath) {
    // Check if file exists
    if (!PathFileExistsW(exportLuaPath.c_str())) {
        return FileState::DoesNotExist;
    }

    // Try to read the file
    std::wifstream file(exportLuaPath, std::ios::binary);
    if (!file.is_open()) {
        m_logger.LogError(L"Failed to open Export.lua for analysis: " + exportLuaPath);
        return FileState::ExistsCorrupted;
    }

    // Read entire file content
    std::wstring content((std::istreambuf_iterator<wchar_t>(file)),
                         std::istreambuf_iterator<wchar_t>());
    file.close();

    // Check for UTF-8 BOM and handle it
    if (!content.empty() && content[0] == 0xFEFF) {
        content.erase(0, 1); // Remove BOM
    }

    // Check for Disco section
    if (content.find(DISCO_SECTION_BEGIN) != std::wstring::npos) {
        // Verify that END marker also exists
        if (content.find(DISCO_SECTION_END) != std::wstring::npos) {
            return FileState::ExistsWithDiscoEntry;
        } else {
            m_logger.LogError(L"Export.lua has BEGIN marker but no END marker - corrupted");
            return FileState::ExistsCorrupted;
        }
    }

    // File exists but no Disco entry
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

        // Create new file with header and Disco entry
        std::wofstream file(exportLuaPath, std::ios::binary);
        if (!file.is_open()) {
            m_logger.LogError(L"Failed to create Export.lua: " + exportLuaPath);
            return false;
        }

        file << L"-- DCS World Export.lua\n";
        file << L"-- Created by Disco Flight Assistant installer\n";
        file << L"\n";
        file << entry;
        file.close();

        m_logger.Log(L"Created new Export.lua with Disco entry");
        return ValidateLuaSyntax(exportLuaPath);
    }

    if (state == FileState::ExistsNoDiscoEntry) {
        // Read existing content
        std::wifstream fileIn(exportLuaPath, std::ios::binary);
        if (!fileIn.is_open()) {
            m_logger.LogError(L"Failed to open Export.lua for appending: " + exportLuaPath);
            return false;
        }

        std::wstring content((std::istreambuf_iterator<wchar_t>(fileIn)),
                             std::istreambuf_iterator<wchar_t>());
        fileIn.close();

        // Remove UTF-8 BOM if present
        if (!content.empty() && content[0] == 0xFEFF) {
            content.erase(0, 1);
        }

        // Append Disco entry with blank line separator
        std::wofstream fileOut(exportLuaPath, std::ios::binary);
        if (!fileOut.is_open()) {
            m_logger.LogError(L"Failed to write Export.lua: " + exportLuaPath);
            return false;
        }

        fileOut << content;
        if (!content.empty() && content.back() != L'\n') {
            fileOut << L"\n";
        }
        fileOut << L"\n";
        fileOut << entry;
        fileOut.close();

        m_logger.Log(L"Appended Disco entry to existing Export.lua");
        return ValidateLuaSyntax(exportLuaPath);
    }

    if (state == FileState::ExistsWithDiscoEntry) {
        // Read existing content
        std::wifstream fileIn(exportLuaPath, std::ios::binary);
        if (!fileIn.is_open()) {
            m_logger.LogError(L"Failed to open Export.lua for updating: " + exportLuaPath);
            return false;
        }

        std::wstring content((std::istreambuf_iterator<wchar_t>(fileIn)),
                             std::istreambuf_iterator<wchar_t>());
        fileIn.close();

        // Remove UTF-8 BOM if present
        if (!content.empty() && content[0] == 0xFEFF) {
            content.erase(0, 1);
        }

        // Find and replace Disco section
        size_t beginPos, endPos;
        if (!FindDiscoSection(content, beginPos, endPos)) {
            m_logger.LogError(L"Failed to locate Disco section markers");
            return false;
        }

        // Replace the section (from BEGIN to END inclusive)
        content.replace(beginPos, endPos - beginPos, entry);

        // Write updated content
        std::wofstream fileOut(exportLuaPath, std::ios::binary);
        if (!fileOut.is_open()) {
            m_logger.LogError(L"Failed to write updated Export.lua: " + exportLuaPath);
            return false;
        }

        fileOut << content;
        fileOut.close();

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
    std::wifstream fileIn(exportLuaPath, std::ios::binary);
    if (!fileIn.is_open()) {
        m_logger.LogError(L"Failed to open Export.lua for removal: " + exportLuaPath);
        return false;
    }

    std::wstring content((std::istreambuf_iterator<wchar_t>(fileIn)),
                         std::istreambuf_iterator<wchar_t>());
    fileIn.close();

    // Remove UTF-8 BOM if present
    if (!content.empty() && content[0] == 0xFEFF) {
        content.erase(0, 1);
    }

    // Find Disco section
    size_t beginPos, endPos;
    if (!FindDiscoSection(content, beginPos, endPos)) {
        m_logger.LogError(L"Failed to locate Disco section for removal");
        return false;
    }

    // Remove the section
    content.erase(beginPos, endPos - beginPos);

    // Clean up extra blank lines (max 2 consecutive newlines)
    size_t pos = 0;
    while ((pos = content.find(L"\n\n\n", pos)) != std::wstring::npos) {
        content.replace(pos, 3, L"\n\n");
    }

    // Write cleaned content
    std::wofstream fileOut(exportLuaPath, std::ios::binary);
    if (!fileOut.is_open()) {
        m_logger.LogError(L"Failed to write Export.lua after removal: " + exportLuaPath);
        return false;
    }

    fileOut << content;
    fileOut.close();

    m_logger.Log(L"Removed Disco entry from Export.lua");
    return ValidateLuaSyntax(exportLuaPath);
}

bool ExportLuaEditor::ValidateLuaSyntax(const std::wstring& exportLuaPath) {
    std::wifstream file(exportLuaPath, std::ios::binary);
    if (!file.is_open()) {
        m_logger.LogError(L"Failed to open Export.lua for validation: " + exportLuaPath);
        return false;
    }

    std::wstring content((std::istreambuf_iterator<wchar_t>(file)),
                         std::istreambuf_iterator<wchar_t>());
    file.close();

    // Remove UTF-8 BOM if present
    if (!content.empty() && content[0] == 0xFEFF) {
        content.erase(0, 1);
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

std::wstring ExportLuaEditor::GenerateDiscoEntry(const std::wstring& installPath,
                                                  const std::wstring& version) {
    // Get current date
    SYSTEMTIME st;
    GetLocalTime(&st);

    std::wstringstream date;
    date << std::setfill(L'0') << std::setw(4) << st.wYear << L"-"
         << std::setw(2) << st.wMonth << L"-"
         << std::setw(2) << st.wDay;

    // Build the exact entry format
    std::wstringstream entry;
    entry << L"-- [BEGIN] Disco Flight Assistant v" << version 
          << L" (installed " << date.str() << L")\n";
    entry << L"local DiscoExportPath = [[" << installPath << L"\\bin\\DiscoExport.lua]]\n";
    entry << L"if lfs.attributes(DiscoExportPath, \"mode\") == \"file\" then\n";
    entry << L"    local ok, err = pcall(dofile, DiscoExportPath)\n";
    entry << L"    if not ok then\n";
    entry << L"        log.write(\"Disco\", log.ERROR, \"Failed to load export: \" .. tostring(err))\n";
    entry << L"    end\n";
    entry << L"else\n";
    entry << L"    log.write(\"Disco\", log.WARNING, \"Export script not found: \" .. DiscoExportPath)\n";
    entry << L"end\n";
    entry << L"-- [END] Disco Flight Assistant\n";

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
