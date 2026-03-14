#include "InstallLogger.h"
#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>

// ============================================================================
// Minimal JSON Writer - No external dependencies
// ============================================================================

class JsonWriter {
public:
    JsonWriter() : m_indent(0) {}

    void BeginObject() {
        m_ss << "{\n";
        m_indent++;
    }

    void EndObject() {
        m_indent--;
        Indent();
        m_ss << "}";
    }

    void WriteKey(const std::wstring& key) {
        Indent();
        m_ss << L"\"" << EscapeString(key) << L"\": ";
    }

    void WriteString(const std::wstring& value) {
        m_ss << L"\"" << EscapeString(value) << L"\"";
    }

    void WriteArray(const std::vector<std::wstring>& values) {
        m_ss << L"[\n";
        m_indent++;

        for (size_t i = 0; i < values.size(); ++i) {
            Indent();
            WriteString(values[i]);
            if (i < values.size() - 1) {
                m_ss << L",";
            }
            m_ss << L"\n";
        }

        m_indent--;
        Indent();
        m_ss << L"]";
    }

    void WriteComma() {
        m_ss << L",\n";
    }

    std::wstring ToString() const {
        return m_ss.str();
    }

private:
    std::wstringstream m_ss;
    int m_indent;

    void Indent() {
        for (int i = 0; i < m_indent; ++i) {
            m_ss << L"  ";
        }
    }

    std::wstring EscapeString(const std::wstring& str) {
        std::wstring escaped;
        for (wchar_t ch : str) {
            switch (ch) {
                case L'"':  escaped += L"\\\""; break;
                case L'\\': escaped += L"\\\\"; break;
                case L'\n': escaped += L"\\n"; break;
                case L'\r': escaped += L"\\r"; break;
                case L'\t': escaped += L"\\t"; break;
                default:    escaped += ch; break;
            }
        }
        return escaped;
    }
};

// ============================================================================
// Minimal JSON Parser - Fixed format, machine-generated
// ============================================================================

class JsonParser {
public:
    explicit JsonParser(const std::wstring& json) : m_json(json), m_pos(0) {}

    bool ParseObject() {
        SkipWhitespace();
        if (!Match(L'{')) return false;
        return true;
    }

    bool ReadKey(std::wstring& key) {
        SkipWhitespace();
        if (m_pos >= m_json.length()) return false;
        if (m_json[m_pos] == L'}') return false; // End of object

        if (!Match(L'"')) return false;
        key = ReadStringUntil(L'"');
        Match(L'"'); // consume closing quote
        SkipWhitespace();
        if (!Match(L':')) return false;
        return true;
    }

    std::wstring ReadString() {
        SkipWhitespace();
        if (!Match(L'"')) return L"";
        std::wstring value = ReadStringUntil(L'"');
        Match(L'"'); // consume closing quote
        SkipWhitespace();
        Match(L','); // Optional comma
        return UnescapeString(value);
    }

    std::vector<std::wstring> ReadArray() {
        std::vector<std::wstring> result;
        SkipWhitespace();
        if (!Match(L'[')) return result;

        while (true) {
            SkipWhitespace();
            if (Match(L']')) break;

            if (Match(L'"')) {
                std::wstring value = ReadStringUntil(L'"');
                Match(L'"'); // consume closing quote
                result.push_back(UnescapeString(value));
            }

            SkipWhitespace();
            if (!Match(L',')) {
                SkipWhitespace();
                Match(L']');
                break;
            }
        }

        SkipWhitespace();
        Match(L','); // Optional comma after array
        return result;
    }

private:
    std::wstring m_json;
    size_t m_pos;

    void SkipWhitespace() {
        while (m_pos < m_json.length() && 
               (m_json[m_pos] == L' ' || m_json[m_pos] == L'\n' || 
                m_json[m_pos] == L'\r' || m_json[m_pos] == L'\t')) {
            m_pos++;
        }
    }

    bool Match(wchar_t ch) {
        if (m_pos < m_json.length() && m_json[m_pos] == ch) {
            m_pos++;
            return true;
        }
        return false;
    }

    std::wstring ReadStringUntil(wchar_t delimiter) {
        std::wstring result;
        while (m_pos < m_json.length() && m_json[m_pos] != delimiter) {
            if (m_json[m_pos] == L'\\' && m_pos + 1 < m_json.length()) {
                m_pos++; // Skip backslash
                result += m_json[m_pos];
            } else {
                result += m_json[m_pos];
            }
            m_pos++;
        }
        return result;
    }

    std::wstring UnescapeString(const std::wstring& str) {
        std::wstring unescaped;
        for (size_t i = 0; i < str.length(); ++i) {
            if (str[i] == L'\\' && i + 1 < str.length()) {
                switch (str[i + 1]) {
                    case L'n':  unescaped += L'\n'; i++; break;
                    case L'r':  unescaped += L'\r'; i++; break;
                    case L't':  unescaped += L'\t'; i++; break;
                    case L'"':  unescaped += L'"'; i++; break;
                    case L'\\': unescaped += L'\\'; i++; break;
                    default:    unescaped += str[i]; break;
                }
            } else {
                unescaped += str[i];
            }
        }
        return unescaped;
    }
};

// ============================================================================
// Helper: ISO 8601 timestamp (YYYY-MM-DD HH:MM:SS)
// ============================================================================

std::wstring GetIsoTimestamp() {
    SYSTEMTIME st;
    GetLocalTime(&st);

    std::wstringstream ss;
    ss << std::setfill(L'0')
       << std::setw(4) << st.wYear << L"-"
       << std::setw(2) << st.wMonth << L"-"
       << std::setw(2) << st.wDay << L" "
       << std::setw(2) << st.wHour << L":"
       << std::setw(2) << st.wMinute << L":"
       << std::setw(2) << st.wSecond;

    return ss.str();
}

std::wstring GetTimestamp() {
    return L"[" + GetIsoTimestamp() + L"] ";
}

// ============================================================================
// InstallLogger Implementation
// ============================================================================

InstallLogger::InstallLogger(const std::wstring& logFilePath)
    : m_logFilePath(logFilePath) {

    m_diagLogPath = GetDiagnosticLogPath();

    // Open text log immediately so entries are visible even if the process crashes.
    // Imbue with the system locale so non-ASCII wide characters (accented names, etc.)
    // are encoded correctly rather than replaced with '?' by the default "C" locale.
    m_diagFile.imbue(std::locale(""));
    m_diagFile.open(m_diagLogPath, std::ios::out | std::ios::trunc);
    if (m_diagFile.is_open()) {
        m_diagFile << L"========================================\n";
        m_diagFile << L" Disco Flight Assistant - Install Log\n";
        m_diagFile << L"========================================\n";
        m_diagFile << L"JSON log: " << logFilePath << L"\n";
        m_diagFile << L"Diag log: " << m_diagLogPath << L"\n";
        m_diagFile << L"========================================\n\n";
        m_diagFile.flush();
    }
}

InstallLogger::~InstallLogger() {
    WriteLogFile();
    if (m_diagFile.is_open()) {
        m_diagFile << L"\n[Log closed]\n";
        m_diagFile.close();
    }
}

// ============================================================================
// Private helper: write a line to the plain-text diagnostic log immediately
// ============================================================================

void InstallLogger::WriteToTextLogUnlocked(const std::wstring& entry) {
    if (m_diagFile.is_open()) {
        m_diagFile << entry << L"\n";
        m_diagFile.flush();
    }
    OutputDebugStringW((entry + L"\n").c_str());
}

void InstallLogger::WriteToTextLog(const std::wstring& entry) {
    std::lock_guard<std::mutex> lock(m_mutex);
    WriteToTextLogUnlocked(entry);
}

// ============================================================================
// Static: return Desktop path for the diagnostic log
// ============================================================================

std::wstring InstallLogger::GetDiagnosticLogPath() {
    wchar_t desktopPath[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desktopPath))) {
        return std::wstring(desktopPath) + L"\\DiscoInstaller_Diagnostic.log";
    }
    // Fallback: temp dir
    wchar_t tempPath[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tempPath);
    return std::wstring(tempPath) + L"DiscoInstaller_Diagnostic.log";
}

void InstallLogger::SetInstallPath(const std::wstring& installPath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_installPath = installPath;
}

void InstallLogger::Log(const std::wstring& msg) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::wstring entry = GetTimestamp() + msg;
    m_logLines.push_back(entry);
    WriteToTextLogUnlocked(entry);
}

void InstallLogger::LogError(const std::wstring& msg) {
    std::lock_guard<std::mutex> lock(m_mutex);
    std::wstring entry = GetTimestamp() + L"ERROR: " + msg;
    m_logLines.push_back(entry);
    WriteToTextLogUnlocked(entry);
}

void InstallLogger::LogWin32Error(const std::wstring& context, unsigned long errorCode) {
    wchar_t msgBuf[512] = {};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, errorCode, 0, msgBuf, 512, nullptr);

    // Strip trailing newlines from FormatMessage output
    std::wstring sysMsg(msgBuf);
    while (!sysMsg.empty() && (sysMsg.back() == L'\n' || sysMsg.back() == L'\r')) {
        sysMsg.pop_back();
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    std::wstring entry = GetTimestamp() + L"WIN32 ERROR in [" + context
                       + L"]: code=" + std::to_wstring(errorCode)
                       + L" - " + sysMsg;
    m_logLines.push_back(entry);
    WriteToTextLogUnlocked(entry);
}

void InstallLogger::LogException(const char* what) {
    std::lock_guard<std::mutex> lock(m_mutex);
    int len = MultiByteToWideChar(CP_UTF8, 0, what, -1, nullptr, 0);
    std::wstring wideWhat(len > 1 ? len - 1 : 0, L'\0');
    if (len > 1) MultiByteToWideChar(CP_UTF8, 0, what, -1, &wideWhat[0], len - 1);
    std::wstring entry = GetTimestamp() + L"EXCEPTION: " + wideWhat;
    m_logLines.push_back(entry);
    WriteToTextLogUnlocked(entry);
}

void InstallLogger::LogInstalledFile(const std::wstring& filePath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_installedFiles.push_back(filePath);
    std::wstring entry = GetTimestamp() + L"Installed: " + filePath;
    m_logLines.push_back(entry);
    WriteToTextLogUnlocked(entry);
}

void InstallLogger::LogDCSIntegration(const std::wstring& savedGamesPath,
                                      const std::wstring& exportLuaPath,
                                      const std::wstring& backupPath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_exportLuaPaths.push_back(exportLuaPath);
    m_logLines.push_back(GetTimestamp() + L"DCS Integration: " + savedGamesPath);
    m_logLines.push_back(GetTimestamp() + L"  Export.lua: " + exportLuaPath);
    m_logLines.push_back(GetTimestamp() + L"  Backup: " + backupPath);
    WriteToTextLogUnlocked(GetTimestamp() + L"DCS Integration: " + savedGamesPath);
    WriteToTextLogUnlocked(GetTimestamp() + L"  Export.lua: " + exportLuaPath);
    WriteToTextLogUnlocked(GetTimestamp() + L"  Backup: " + backupPath);
}

void InstallLogger::LogRegistryKey(const std::wstring& keyPath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_registryKeys.push_back(keyPath);
    std::wstring entry = GetTimestamp() + L"Registry: " + keyPath;
    m_logLines.push_back(entry);
    WriteToTextLogUnlocked(entry);
}

void InstallLogger::LogShortcut(const std::wstring& lnkPath) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_shortcutPaths.push_back(lnkPath);
    std::wstring entry = GetTimestamp() + L"Shortcut: " + lnkPath;
    m_logLines.push_back(entry);
    WriteToTextLogUnlocked(entry);
}

void InstallLogger::WriteLogFile() {
    std::lock_guard<std::mutex> lock(m_mutex);

    // Build JSON using JsonWriter
    JsonWriter writer;
    writer.BeginObject();

    // Version
    writer.WriteKey(L"version");
    writer.WriteString(L"1.0.0");
    writer.WriteComma();

    // Install date (ISO 8601)
    writer.WriteKey(L"installDate");
    writer.WriteString(GetIsoTimestamp());
    writer.WriteComma();

    // Install directory — recorded directly by InstallEngine via SetInstallPath()
    writer.WriteKey(L"installDir");
    writer.WriteString(m_installPath);
    writer.WriteComma();

    // Installed files
    writer.WriteKey(L"installedFiles");
    writer.WriteArray(m_installedFiles);
    writer.WriteComma();

    // Export.lua paths
    writer.WriteKey(L"exportLuaPaths");
    writer.WriteArray(m_exportLuaPaths);
    writer.WriteComma();

    // Registry keys
    writer.WriteKey(L"registryKeys");
    writer.WriteArray(m_registryKeys);
    writer.WriteComma();

    // Shortcut paths
    writer.WriteKey(L"shortcutPaths");
    writer.WriteArray(m_shortcutPaths);
    writer.WriteComma();

    // Firewall rule name
    writer.WriteKey(L"firewallRuleName");
    writer.WriteString(m_firewallRule.empty() ? L"" : m_firewallRule);
    writer.WriteComma();

    // Log lines
    writer.WriteKey(L"logLines");
    writer.WriteArray(m_logLines);

    writer.EndObject();

    const std::wstring json = writer.ToString() + L"\n";

    // Always write the temp/diagnostic JSON log (used for post-mortem debugging).
    {
        std::wofstream file(m_logFilePath);
        file.imbue(std::locale(""));
        if (file.is_open()) {
            file << json;
        }
    }

    // Also write install_log.json to <installPath>\bin\logs\ so the uninstaller
    // can find it.  The uninstaller looks in three places (see UninstallerApp.cpp):
    //   1. <installPath>\bin\logs\install_log.json   ← written here
    //   2. default path C:\Program Files\...\bin\logs  ← covered by (1)
    //   3. <uninstaller_exe_dir>\bin\logs\install_log.json (exe is at install root)
    // We must not hold m_mutex while opening files; it is already held by the
    // caller, but all member reads are done at this point so the lock is fine.
    if (!m_installPath.empty()) {
        // Ensure bin\logs\ exists before attempting to create the file —
        // the directory chain may not yet exist if installation failed early.
        CreateDirectoryW((m_installPath + L"\\bin").c_str(), nullptr);       // no-op if exists
        CreateDirectoryW((m_installPath + L"\\bin\\logs").c_str(), nullptr); // no-op if exists

        std::wstring installLog = m_installPath + L"\\bin\\logs\\install_log.json";
        std::wofstream installFile(installLog);
        installFile.imbue(std::locale(""));
        if (installFile.is_open()) {
            installFile << json;
        } else {
            // Non-fatal: write a note to the diagnostic log only (already locked)
            WriteToTextLogUnlocked(L"[WARNING] Could not write install_log.json to: "
                                   + installLog);
        }
    }
}

InstallLogger::InstallRecord InstallLogger::ReadLogFile(const std::wstring& logFilePath) {
    InstallRecord record;

    // Read entire file
    std::wifstream file(logFilePath);
    if (!file.is_open()) {
        return record; // Empty record
    }

    std::wstring json((std::istreambuf_iterator<wchar_t>(file)),
                      std::istreambuf_iterator<wchar_t>());
    file.close();

    // Parse JSON
    JsonParser parser(json);
    if (!parser.ParseObject()) {
        return record;
    }

    std::wstring key;
    while (parser.ReadKey(key)) {
        if (key == L"version") {
            record.version = parser.ReadString();
        }
        else if (key == L"installDate") {
            record.installDate = parser.ReadString();
        }
        else if (key == L"installDir") {
            record.installDir = parser.ReadString();
        }
        else if (key == L"installedFiles") {
            record.installedFiles = parser.ReadArray();
        }
        else if (key == L"exportLuaPaths") {
            record.exportLuaPaths = parser.ReadArray();
        }
        else if (key == L"registryKeys") {
            record.registryKeys = parser.ReadArray();
        }
        else if (key == L"shortcutPaths") {
            record.shortcutPaths = parser.ReadArray();
        }
        else if (key == L"firewallRuleName") {
            record.firewallRuleName = parser.ReadString();
        }
        else if (key == L"logLines") {
            // Skip log lines for now (not needed for uninstall)
            parser.ReadArray();
        }
    }

    return record;
}
