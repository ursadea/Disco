#pragma once

#include "../../installer/logging/InstallLogger.h"
#include <string>

// ============================================================================
// InstallLogReader - Parses install_log.json for uninstaller
// ============================================================================

class InstallLogReader {
public:
    static bool Read(const std::wstring& logPath, InstallLogger::InstallRecord& outRecord);
};
