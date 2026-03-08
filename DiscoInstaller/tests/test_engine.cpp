#include "engine/SystemProbe.h"
#include "engine/RegistryManager.h"
#include "engine/FileOperations.h"
#include "engine/InstallerConfig.h"
#include "logging/InstallLogger.h"
#include "logging/RollbackManager.h"
#include <iostream>
#include <windows.h>
#include <filesystem>

// ============================================================================
// Console test harness for testing installer engine without GUI
// Build with: cmake -DDISCO_BUILD_INSTALLER_TESTS=ON
// ============================================================================

void PrintSeparator() {
    std::wcout << L"==============================================\n";
}

void PrintHeader(const wchar_t* title) {
    PrintSeparator();
    std::wcout << title << L"\n";
    PrintSeparator();
}

void PrintSubsection(const wchar_t* title) {
    std::wcout << L"\n[" << title << L"]\n";
}

void TestFileOperations(InstallLogger& logger, RollbackManager& rollback) {
    PrintSubsection(L"Testing FileOperations");

    FileOperations fileOps(rollback, logger);

    // Create a test directory in TEMP
    wchar_t tempPath[MAX_PATH];
    GetTempPathW(MAX_PATH, tempPath);
    std::wstring testDir = std::wstring(tempPath) + L"DiscoInstallerTest";

    std::wcout << L"  Test directory: " << testDir << L"\n";

    // Test 1: Create directory
    std::wcout << L"  Test 1: CreateDir...";
    if (fileOps.CreateDir(testDir)) {
        std::wcout << L" OK\n";
    } else {
        std::wcout << L" FAILED\n";
        return;
    }

    // Test 2: Create a test file to copy
    std::wstring srcFile = std::wstring(tempPath) + L"test_source.txt";
    std::wofstream testSrc(srcFile);
    testSrc << L"Disco Flight Assistant Test File\n";
    testSrc << L"This file is used to test the installer's file operations.\n";
    testSrc.close();

    // Test 3: Copy file
    std::wstring dstFile = testDir + L"\\test_copy.txt";
    std::wcout << L"  Test 2: CopyFile...";
    if (fileOps.CopyFile(srcFile, dstFile)) {
        std::wcout << L" OK\n";
    } else {
        std::wcout << L" FAILED\n";
    }

    // Test 4: Backup file
    std::wcout << L"  Test 3: BackupFile...";
    std::wstring backupPath = fileOps.BackupFile(dstFile);
    if (!backupPath.empty() && PathFileExistsW(backupPath.c_str())) {
        std::wcout << L" OK\n";
        std::wcout << L"    Backup: " << backupPath << L"\n";
    } else {
        std::wcout << L" FAILED\n";
    }

    // Test 5: Create subdirectory structure
    std::wstring subDir = testDir + L"\\SubDir";
    std::wcout << L"  Test 4: CreateDir (subdirectory)...";
    if (fileOps.CreateDir(subDir)) {
        std::wcout << L" OK\n";
    } else {
        std::wcout << L" FAILED\n";
    }

    // Test 6: CopyDirTree
    std::wstring srcTree = testDir;
    std::wstring dstTree = testDir + L"_Copy";
    std::wcout << L"  Test 5: CopyDirTree...";
    if (fileOps.CopyDirTree(srcTree, dstTree)) {
        std::wcout << L" OK\n";
    } else {
        std::wcout << L" FAILED\n";
    }

    // Test 7: SetReadOnly
    std::wcout << L"  Test 6: SetReadOnly...";
    if (fileOps.SetReadOnly(dstFile, true)) {
        DWORD attrs = GetFileAttributesW(dstFile.c_str());
        if (attrs & FILE_ATTRIBUTE_READONLY) {
            std::wcout << L" OK\n";
            // Remove read-only for cleanup
            fileOps.SetReadOnly(dstFile, false);
        } else {
            std::wcout << L" FAILED (attribute not set)\n";
        }
    } else {
        std::wcout << L" FAILED\n";
    }

    // Test 8: Rollback count
    std::wcout << L"  Rollback actions registered: " << (rollback.HasActions() ? L"Yes" : L"No") << L"\n";

    // Cleanup test files (manual - not using FileOperations to avoid rollback)
    std::wcout << L"\n  Cleaning up test files...\n";
    std::filesystem::remove_all(std::wstring(testDir));
    std::filesystem::remove_all(std::wstring(dstTree));
    DeleteFileW(srcFile.c_str());

    // Clear rollback stack since we're cleaning up manually
    rollback.Clear();
}

int main() {
    std::wcout << L"==============================================\n";
    std::wcout << L"Disco Flight Assistant Installer Test Harness\n";
    std::wcout << L"==============================================\n\n";

    // Initialize COM
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // Create config and dependencies
    InstallerConfig config;
    InstallLogger logger(L"test_log.txt");
    RollbackManager rollback;

    // Test SystemProbe
    PrintSubsection(L"Testing SystemProbe");
    SystemProbe probe;
    if (probe.Probe(config)) {
        std::wcout << L"  OS Version: " << config.detectedOSVersion << L"\n";
        std::wcout << L"  Is Admin: " << (config.isAdmin ? L"Yes" : L"No") << L"\n";
        std::wcout << L"  Is x64: " << (config.isX64 ? L"Yes" : L"No") << L"\n";
        std::wcout << L"  Available Disk: " << (config.availableDiskBytes / (1024 * 1024)) << L" MB\n";
        std::wcout << L"  DCS Instances Found: " << config.dcsInstances.size() << L"\n";

        for (const auto& dcs : config.dcsInstances) {
            std::wcout << L"    - " << dcs.name << L"\n";
            std::wcout << L"      Install: " << dcs.installPath << L"\n";
            std::wcout << L"      Saved Games: " << dcs.savedGamesPath << L"\n";
        }
    } else {
        std::wcout << L"  SystemProbe failed!\n";
    }

    // Test Registry
    PrintSubsection(L"Testing Registry");
    std::wstring existingPath;
    if (RegistryManager::ReadString(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Disco Flight Assistant", L"InstallPath", existingPath)) {
        std::wcout << L"  Existing install found: " << existingPath << L"\n";
    } else {
        std::wcout << L"  No existing install detected\n";
    }

    // Test FileOperations
    TestFileOperations(logger, rollback);

    PrintSeparator();
    std::wcout << L"\nAll tests complete. Check test_log.txt for details.\n";
    std::wcout << L"Press Enter to exit...";
    std::cin.get();

    CoUninitialize();
    return 0;
}
