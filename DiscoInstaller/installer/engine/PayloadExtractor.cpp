#include "PayloadExtractor.h"
#include "logging/InstallLogger.h"
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <filesystem>

// Include miniz single-header declarations (implementation provided by miniz.c)
#include "miniz.h"

#pragma comment(lib, "shlwapi.lib")

PayloadExtractor::PayloadExtractor(InstallLogger& logger)
    : m_logger(logger), m_extracted(false) {
}

PayloadExtractor::~PayloadExtractor() {
    Cleanup();
}

bool PayloadExtractor::Extract() {
    if (m_extracted) {
        return true; // Already extracted
    }
    
    m_logger.Log(L"Starting payload extraction");
    
    // Find the payload resource
    HRSRC hResource = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_PAYLOAD), L"PAYLOAD");
    if (!hResource) {
        m_logger.LogError(L"Failed to find payload resource");
        return false;
    }
    
    // Load the resource
    HGLOBAL hLoadedResource = LoadResource(nullptr, hResource);
    if (!hLoadedResource) {
        m_logger.LogError(L"Failed to load payload resource");
        return false;
    }
    
    // Lock the resource to get a pointer
    void* pResourceData = LockResource(hLoadedResource);
    if (!pResourceData) {
        m_logger.LogError(L"Failed to lock payload resource");
        return false;
    }
    
    // Get resource size
    DWORD resourceSize = SizeofResource(nullptr, hResource);
    if (resourceSize == 0) {
        m_logger.LogError(L"Payload resource is empty");
        return false;
    }
    
    m_logger.Log(L"Payload resource found: " + std::to_wstring(resourceSize) + L" bytes");
    
    // Create extraction directory in TEMP
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    
    ULONGLONG tickCount = GetTickCount64();
    m_extractPath = std::wstring(tempPath) + L"DiscoInstaller_" + std::to_wstring(tickCount);
    
    if (!CreateDirectoryW(m_extractPath.c_str(), nullptr)) {
        DWORD error = GetLastError();
        if (error != ERROR_ALREADY_EXISTS) {
            m_logger.LogError(L"Failed to create extraction directory: " + m_extractPath);
            return false;
        }
    }
    
    m_logger.Log(L"Extracting to: " + m_extractPath);
    
    // Extract the zip using miniz
    mz_zip_archive zip;
    memset(&zip, 0, sizeof(zip));
    
    // Initialize zip archive from memory
    if (!mz_zip_reader_init_mem(&zip, pResourceData, resourceSize, 0)) {
        m_logger.LogError(L"Failed to initialize zip reader");
        return false;
    }
    
    // Get number of files in archive
    mz_uint numFiles = mz_zip_reader_get_num_files(&zip);
    m_logger.Log(L"Extracting " + std::to_wstring(numFiles) + L" files from payload");
    
    // Extract each file
    bool success = true;
    for (mz_uint i = 0; i < numFiles; i++) {
        // Get file info
        mz_zip_archive_file_stat fileStat;
        if (!mz_zip_reader_file_stat(&zip, i, &fileStat)) {
            m_logger.LogError(L"Failed to get file stat for index " + std::to_wstring(i));
            success = false;
            break;
        }
        
        // Skip directories
        if (mz_zip_reader_is_file_a_directory(&zip, i)) {
            continue;
        }
        
        // Convert filename to wide string
        int wideLen = MultiByteToWideChar(CP_UTF8, 0, fileStat.m_filename, -1, nullptr, 0);
        std::wstring wideFilename(wideLen, 0);
        MultiByteToWideChar(CP_UTF8, 0, fileStat.m_filename, -1, &wideFilename[0], wideLen);

        // Build full output path
        std::wstring outputPath = m_extractPath + L"\\" + wideFilename;

        // Create subdirectories if needed
        size_t lastSlash = outputPath.find_last_of(L'\\');
        if (lastSlash != std::wstring::npos) {
            std::wstring dir = outputPath.substr(0, lastSlash);
            SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        }

        // Convert output path to narrow string for miniz
        int narrowLen = WideCharToMultiByte(CP_UTF8, 0, outputPath.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string narrowPath(narrowLen, 0);
        WideCharToMultiByte(CP_UTF8, 0, outputPath.c_str(), -1, &narrowPath[0], narrowLen, nullptr, nullptr);

        // Extract file to disk
        if (!mz_zip_reader_extract_to_file(&zip, i, narrowPath.c_str(), 0)) {
            m_logger.LogError(L"Failed to extract: " + wideFilename);
            success = false;
            break;
        }
    }
    
    // Cleanup zip reader
    mz_zip_reader_end(&zip);
    
    if (!success) {
        Cleanup();
        return false;
    }
    
    m_extracted = true;
    m_logger.Log(L"Payload extraction completed successfully");
    
    return true;
}

void PayloadExtractor::Cleanup() {
    if (m_extractPath.empty()) {
        return;
    }
    
    m_logger.Log(L"Cleaning up extraction directory: " + m_extractPath);
    
    try {
        std::filesystem::remove_all(m_extractPath);
        m_extractPath.clear();
        m_extracted = false;
    } catch (const std::exception& ex) {
        m_logger.LogException(ex.what());
    }
}

std::wstring PayloadExtractor::GetExtractPath() const {
    return m_extractPath;
}
