#include "DCSIntegration.h"
#include "logging/InstallLogger.h"
#include "logging/RollbackManager.h"
#include "ExportLuaEditor.h"
#include <windows.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

bool DCSIntegration::RunInstall(InstallerConfig& config,
                                 InstallLogger& logger,
                                 RollbackManager& rollback) {
    std::vector<DCSInstance*> selected;
    for (auto& dcs : config.dcsInstances) {
        if (dcs.selected) {
            selected.push_back(&dcs);
        }
    }

    if (selected.empty()) {
        logger.Log(L"DCS integration skipped: no selected DCS instances");
        return true;
    }

    ExportLuaEditor editor(logger);

    for (auto* dcs : selected) {
        std::wstring scriptsDir = dcs->savedGamesPath + L"\\Scripts";
        std::wstring exportLuaPath = scriptsDir + L"\\Export.lua";

        if (!PathFileExistsW(scriptsDir.c_str())) {
            CreateDirectoryW(scriptsDir.c_str(), nullptr);
        }

        std::wstring backupPath;
        if (PathFileExistsW(exportLuaPath.c_str())) {
            backupPath = editor.BackupFile(exportLuaPath);
            if (backupPath.empty()) {
                logger.LogError(L"Failed to backup Export.lua for: " + dcs->name);
                return false;
            }
        }

        if (!editor.Install(exportLuaPath, config.installPath, L"1.0.0")) {
            logger.LogError(L"Failed to integrate Export.lua for: " + dcs->name);
            return false;
        }

        logger.LogDCSIntegration(dcs->savedGamesPath, exportLuaPath, backupPath);

        // Rollback: restore backup or remove injected entry.
        // Capture logger by pointer rather than by reference so the lambda's
        // lifetime requirements are explicit at the call site.
        InstallLogger* loggerPtr = &logger;
        rollback.Push([exportLuaPath, backupPath, loggerPtr]() {
            ExportLuaEditor rollbackEditor(*loggerPtr);
            if (!backupPath.empty() && PathFileExistsW(backupPath.c_str())) {
                CopyFileW(backupPath.c_str(), exportLuaPath.c_str(), FALSE);
            } else {
                rollbackEditor.Remove(exportLuaPath);
            }
        });
    }

    logger.Log(L"DCS integration completed");
    return true;
}

bool DCSIntegration::RunUninstall(const std::vector<std::wstring>& exportLuaPaths,
                                   InstallLogger& logger) {
    ExportLuaEditor editor(logger);
    bool allOk = true;

    for (const auto& path : exportLuaPaths) {
        if (!editor.Remove(path)) {
            allOk = false;
            logger.LogError(L"Failed to remove Disco section from: " + path);
        }
    }

    return allOk;
}
