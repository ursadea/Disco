#pragma once

#include <string>

class InstallLogger;

// Resource ID for embedded payload (defined in .rc file)
#define IDR_PAYLOAD 101

// ============================================================================
// PayloadExtractor - Extracts embedded zip payload from resources
// ============================================================================

class PayloadExtractor {
public:
    explicit PayloadExtractor(InstallLogger& logger);
    ~PayloadExtractor();

    // Extract payload to temporary directory
    // Returns false on failure
    bool Extract();

    // Remove extracted files
    void Cleanup();

    // Get the root path where files were extracted
    std::wstring GetExtractPath() const;

private:
    InstallLogger& m_logger;
    std::wstring m_extractPath;
    bool m_extracted;
};
