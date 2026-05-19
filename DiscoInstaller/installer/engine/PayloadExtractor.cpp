#include "PayloadExtractor.h"
#include "../resource.h"
#include <vector>
#include <string>
#include <cstring>

// miniz is provided by the project at external/miniz and added to the include path.
#include "miniz.h"

namespace {

std::wstring FormatSystemErrorMessage(DWORD errorCode) {
    if (errorCode == 0) {
        return L"Unknown error";
    }

    wchar_t* buffer = nullptr;
    DWORD length = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER |
        FORMAT_MESSAGE_FROM_SYSTEM |
        FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        errorCode,
        0,
        reinterpret_cast<LPWSTR>(&buffer),
        0,
        nullptr);

    std::wstring message;
    if (length > 0 && buffer) {
        message.assign(buffer, length);
        while (!message.empty() &&
               (message.back() == L'\r' || message.back() == L'\n' || message.back() == L' ')) {
            message.pop_back();
        }
        LocalFree(buffer);
    } else {
        message = L"Unknown error";
    }

    return message;
}

std::wstring MakeWinApiError(const std::wstring& context, DWORD errorCode) {
    return context + L": " + FormatSystemErrorMessage(errorCode);
}

std::wstring MakeSimpleError(const std::wstring& message) {
    return message;
}

bool PathExists(const std::wstring& path) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES;
}

bool EnsureDirectoryChain(const std::wstring& dirPath) {
    if (dirPath.empty()) {
        return true;
    }

    std::wstring current;
    size_t start = 0;

    if (dirPath.size() >= 2 && dirPath[1] == L':') {
        current = dirPath.substr(0, 2);
        start = 2;
    }

    while (start < dirPath.size() && (dirPath[start] == L'\\' || dirPath[start] == L'/')) {
        current += L'\\';
        ++start;
    }

    while (start < dirPath.size()) {
        size_t slash = dirPath.find_first_of(L"\\/", start);
        std::wstring part = (slash == std::wstring::npos)
            ? dirPath.substr(start)
            : dirPath.substr(start, slash - start);

        if (!part.empty()) {
            if (!current.empty() && current.back() != L'\\') {
                current += L'\\';
            }
            current += part;

            if (!CreateDirectoryW(current.c_str(), nullptr)) {
                DWORD error = ::GetLastError();
                if (error != ERROR_ALREADY_EXISTS) {
                    return false;
                }
            }
        }

        if (slash == std::wstring::npos) {
            break;
        }
        start = slash + 1;
    }

    return true;
}

} // namespace

std::wstring PayloadExtractor::s_lastError;

std::wstring PayloadExtractor::Extract() {
    s_lastError.clear();

    HMODULE hModule = GetModuleHandleW(nullptr);
    if (!hModule) {
        s_lastError = MakeWinApiError(L"GetModuleHandleW(nullptr) failed", ::GetLastError());
        return L"";
    }

    HRSRC hResource = FindResourceW(hModule, MAKEINTRESOURCEW(IDR_PAYLOAD), PAYLOAD);
    if (!hResource) {
        s_lastError = MakeWinApiError(L"FindResourceW(IDR_PAYLOAD, PAYLOAD) failed", ::GetLastError());
        return L"";
    }

    HGLOBAL hLoaded = LoadResource(hModule, hResource);
    if (!hLoaded) {
        s_lastError = MakeWinApiError(L"LoadResource(IDR_PAYLOAD) failed", ::GetLastError());
        return L"";
    }

    void* zipData = LockResource(hLoaded);
    if (!zipData) {
        s_lastError = MakeWinApiError(L"LockResource(IDR_PAYLOAD) failed", ::GetLastError());
        return L"";
    }

    DWORD zipSize = SizeofResource(hModule, hResource);
    if (zipSize == 0) {
        s_lastError = MakeWinApiError(L"SizeofResource(IDR_PAYLOAD) failed", ::GetLastError());
        return L"";
    }

    std::wstring tempDir = CreateUniqueTempDir();
    if (tempDir.empty()) {
        return L"";
    }

    if (!ExtractZipToDir(zipData, static_cast<size_t>(zipSize), tempDir)) {
        DeleteDirRecursive(tempDir);
        return L"";
    }

    return tempDir;
}

void PayloadExtractor::Cleanup(const std::wstring& tempDir) {
    if (tempDir.empty()) {
        return;
    }

    s_lastError.clear();
    DeleteDirRecursive(tempDir);
}

std::wstring PayloadExtractor::GetLastError() {
    return s_lastError;
}

std::wstring PayloadExtractor::CreateUniqueTempDir() {
    s_lastError.clear();

    wchar_t tempPath[MAX_PATH] = {};
    DWORD length = GetTempPathW(MAX_PATH, tempPath);
    if (length == 0 || length >= MAX_PATH) {
        s_lastError = MakeWinApiError(L"GetTempPathW failed", ::GetLastError());
        return L"";
    }

    const std::wstring base = std::wstring(tempPath) + L"DiscoInstaller_" + std::to_wstring(GetTickCount64());

    for (int attempt = 0; attempt < 10; ++attempt) {
        std::wstring candidate = base;
        if (attempt > 0) {
            candidate += L"_" + std::to_wstring(attempt + 1);
        }

        if (CreateDirectoryW(candidate.c_str(), nullptr)) {
            return candidate;
        }

        DWORD error = ::GetLastError();
        if (error != ERROR_ALREADY_EXISTS) {
            s_lastError = MakeWinApiError(L"CreateDirectoryW failed for " + candidate, error);
            return L"";
        }
    }

    s_lastError = MakeSimpleError(L"Failed to create a unique temporary directory after 10 attempts.");
    return L"";
}

bool PayloadExtractor::ExtractZipToDir(const void* zipData, size_t zipSize,
                                       const std::wstring& destDir) {
    s_lastError.clear();

    mz_zip_archive zipArchive;
    std::memset(&zipArchive, 0, sizeof(zipArchive));

    if (!mz_zip_reader_init_mem(&zipArchive, zipData, zipSize, 0)) {
        s_lastError = MakeSimpleError(L"mz_zip_reader_init_mem() failed while opening the embedded payload.");
        return false;
    }

    // Canonicalize destDir once so every entry can be checked against it.
    wchar_t canonDestBuf[MAX_PATH + 1];
    DWORD destCanonLen = GetFullPathNameW(destDir.c_str(), MAX_PATH + 1, canonDestBuf, nullptr);
    if (destCanonLen == 0 || destCanonLen > MAX_PATH) {
        s_lastError = MakeSimpleError(L"Failed to resolve the canonical extraction directory path.");
        mz_zip_reader_end(&zipArchive);
        return false;
    }
    std::wstring canonDestDir(canonDestBuf, destCanonLen);
    // Strip trailing separator for consistent prefix comparison.
    while (!canonDestDir.empty() && canonDestDir.back() == L'\\') {
        canonDestDir.pop_back();
    }

    bool success = true;
    mz_uint fileCount = mz_zip_reader_get_num_files(&zipArchive);

    for (mz_uint i = 0; i < fileCount; ++i) {
        mz_zip_archive_file_stat stat;
        if (!mz_zip_reader_file_stat(&zipArchive, i, &stat)) {
            s_lastError = MakeSimpleError(L"mz_zip_reader_file_stat() failed while reading zip entry metadata.");
            success = false;
            break;
        }

        if (mz_zip_reader_is_file_a_directory(&zipArchive, i)) {
            continue;
        }

        int wideLength = MultiByteToWideChar(CP_UTF8, 0, stat.m_filename, -1, nullptr, 0);
        if (wideLength <= 0) {
            s_lastError = MakeWinApiError(L"MultiByteToWideChar failed while converting zip filename", ::GetLastError());
            success = false;
            break;
        }

        std::wstring filename(static_cast<size_t>(wideLength - 1), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, stat.m_filename, -1, filename.data(), wideLength);
        for (auto& ch : filename) {
            if (ch == L'/') {
                ch = L'\\';
            }
        }

        std::wstring destinationPath = destDir + L"\\" + filename;

        // Security: verify the resolved path stays within destDir.
        // A crafted entry like "../../Windows/evil.dll" would otherwise escape.
        wchar_t canonFileBuf[MAX_PATH + 1];
        DWORD fileCanonLen = GetFullPathNameW(destinationPath.c_str(),
                                              MAX_PATH + 1, canonFileBuf, nullptr);
        bool traversal = (fileCanonLen == 0 || fileCanonLen > MAX_PATH);
        if (!traversal) {
            std::wstring canonFilePath(canonFileBuf, fileCanonLen);
            // The file must start with canonDestDir followed by a separator.
            traversal = (canonFilePath.size() <= canonDestDir.size()) ||
                        (canonFilePath.compare(0, canonDestDir.size(), canonDestDir) != 0) ||
                        (canonFilePath[canonDestDir.size()] != L'\\');
        }
        if (traversal) {
            s_lastError = MakeSimpleError(
                L"Security: ZIP payload contains a path-traversal entry (\"" + filename +
                L"\"). Installation has been aborted.");
            MessageBoxW(nullptr,
                (L"A security violation was detected in the installation package:\n\n" +
                 s_lastError +
                 L"\n\nPlease do not use this installer and report the issue.").c_str(),
                L"Disco Installer \u2014 Security Error",
                MB_OK | MB_ICONERROR);
            success = false;
            break;
        }
        size_t lastSlash = destinationPath.find_last_of(L'\\');
        if (lastSlash != std::wstring::npos) {
            std::wstring destinationDir = destinationPath.substr(0, lastSlash);
            if (!EnsureDirectoryChain(destinationDir)) {
                s_lastError = MakeWinApiError(L"CreateDirectoryW failed for " + destinationDir, ::GetLastError());
                success = false;
                break;
            }
        }

        size_t extractedSize = 0;
        void* extractedData = mz_zip_reader_extract_to_heap(&zipArchive, i, &extractedSize, 0);
        if (!extractedData) {
            s_lastError = MakeSimpleError(L"mz_zip_reader_extract_to_heap() failed while extracting a zip entry.");
            success = false;
            break;
        }

        HANDLE hFile = CreateFileW(destinationPath.c_str(), GENERIC_WRITE, 0, nullptr,
                                   CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) {
            s_lastError = MakeWinApiError(L"CreateFileW failed for " + destinationPath, ::GetLastError());
            mz_free(extractedData);
            success = false;
            break;
        }

        const BYTE* bytes = static_cast<const BYTE*>(extractedData);
        size_t remaining = extractedSize;
        while (remaining > 0) {
            DWORD chunkSize = remaining > static_cast<size_t>(MAXDWORD)
                ? MAXDWORD
                : static_cast<DWORD>(remaining);
            DWORD bytesWritten = 0;

            if (!WriteFile(hFile, bytes, chunkSize, &bytesWritten, nullptr)) {
                s_lastError = MakeWinApiError(L"WriteFile failed for " + destinationPath, ::GetLastError());
                CloseHandle(hFile);
                mz_free(extractedData);
                success = false;
                break;
            }

            if (bytesWritten != chunkSize) {
                s_lastError = MakeSimpleError(L"WriteFile wrote fewer bytes than expected for " + destinationPath);
                CloseHandle(hFile);
                mz_free(extractedData);
                success = false;
                break;
            }

            bytes += bytesWritten;
            remaining -= bytesWritten;
        }

        if (success) {
            if (!CloseHandle(hFile)) {
                s_lastError = MakeWinApiError(L"CloseHandle failed for " + destinationPath, ::GetLastError());
                mz_free(extractedData);
                success = false;
                break;
            }
            mz_free(extractedData);
        }
    }

    mz_zip_reader_end(&zipArchive);
    return success;
}

bool PayloadExtractor::DeleteDirRecursive(const std::wstring& path) {
    if (path.empty()) {
        return true;
    }

    DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        DWORD error = ::GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            return true;
        }
        s_lastError = MakeWinApiError(L"GetFileAttributesW failed for " + path, error);
        return false;
    }

    if ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        if (!DeleteFileW(path.c_str())) {
            s_lastError = MakeWinApiError(L"DeleteFileW failed for " + path, ::GetLastError());
            return false;
        }
        return !PathExists(path);
    }

    std::wstring searchPattern = path + L"\\*";
    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &findData);
    if (hFind == INVALID_HANDLE_VALUE) {
        DWORD error = ::GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) {
            s_lastError = MakeWinApiError(L"FindFirstFileW failed for " + searchPattern, error);
            return false;
        }
    } else {
        do {
            if (std::wcscmp(findData.cFileName, L".") == 0 ||
                std::wcscmp(findData.cFileName, L"..") == 0) {
                continue;
            }

            std::wstring childPath = path + L"\\" + findData.cFileName;
            if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                if (!DeleteDirRecursive(childPath)) {
                    FindClose(hFind);
                    return false;
                }
            } else {
                if (!DeleteFileW(childPath.c_str())) {
                    s_lastError = MakeWinApiError(L"DeleteFileW failed for " + childPath, ::GetLastError());
                    FindClose(hFind);
                    return false;
                }
            }
        } while (FindNextFileW(hFind, &findData));

        DWORD findError = ::GetLastError();
        FindClose(hFind);
        if (findError != ERROR_NO_MORE_FILES) {
            s_lastError = MakeWinApiError(L"FindNextFileW failed for " + searchPattern, findError);
            return false;
        }
    }

    if (!RemoveDirectoryW(path.c_str())) {
        DWORD error = ::GetLastError();
        if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) {
            s_lastError = MakeWinApiError(L"RemoveDirectoryW failed for " + path, error);
            return false;
        }
    }

    return !PathExists(path);
}
