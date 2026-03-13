#include "InstallLogReader.h"

bool InstallLogReader::Read(const std::wstring& logPath, InstallLogger::InstallRecord& outRecord) {
    outRecord = InstallLogger::ReadLogFile(logPath);
    // Consider the read successful if at least one meaningful field was populated.
    return !outRecord.installDir.empty() || !outRecord.installedFiles.empty();
}
