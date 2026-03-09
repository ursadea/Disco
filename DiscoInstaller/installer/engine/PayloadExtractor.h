#ifndef DISCO_INSTALLER_PAYLOAD_EXTRACTOR_H
#define DISCO_INSTALLER_PAYLOAD_EXTRACTOR_H

// NOTE: miniz.h must be available at installer/third_party/miniz.h.
// PayloadExtractor uses miniz for embedded payload zip decompression.

#include <windows.h>
#include <string>
#include <cstdint>

class PayloadExtractor {
public:
    static std::wstring Extract();
    // Finds the PAYLOAD resource inside the running executable,
    // decompresses it to a unique temp directory, and returns the
    // temp directory path. Returns empty string on failure.

    static void Cleanup(const std::wstring& tempDir);
    // Recursively deletes the temp directory created by Extract().
    // Safe to call even if tempDir is empty or doesn't exist.

    static std::wstring GetLastError();
    // Returns a human-readable description of the last error that
    // occurred in Extract() or Cleanup(). Empty if no error.

private:
    static std::wstring s_lastError;
    static std::wstring CreateUniqueTempDir();
    static bool ExtractZipToDir(const void* zipData, size_t zipSize,
                                const std::wstring& destDir);
    static bool DeleteDirRecursive(const std::wstring& path);
};

#endif // DISCO_INSTALLER_PAYLOAD_EXTRACTOR_H
