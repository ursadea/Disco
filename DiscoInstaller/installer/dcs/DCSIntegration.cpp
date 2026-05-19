#include "DCSIntegration.h"
#include "logging/InstallLogger.h"
#include "logging/RollbackManager.h"
#include "engine/FileOperations.h"
#include "engine/FirewallManager.h"
#include "ExportLuaEditor.h"
#include <windows.h>
#include <shlwapi.h>

// windows.h defines CopyFile as CopyFileW/CopyFileA via macro.
// FileOperations exposes a method named CopyFile, so we must undefine
// the macro here exactly as FileOperations.cpp does.
#ifdef CopyFile
#undef CopyFile
#endif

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

    // Validate that the payload was extracted before this phase ran.
    if (config.payloadRoot.empty()) {
        logger.LogError(L"DCS integration: payloadRoot is empty -- payload was not extracted");
        return false;
    }

    const std::wstring srcDiscoDir = config.payloadRoot + L"\\dcs_scripts";

    ExportLuaEditor editor(logger);
    FileOperations fileOps(rollback, logger);

    for (auto* dcs : selected) {
        std::wstring scriptsDir = dcs->savedGamesPath + L"\\Scripts";
        std::wstring exportLuaPath = scriptsDir + L"\\Export.lua";

        if (!PathFileExistsW(scriptsDir.c_str())) {
            // H-2 fix: check return value - continue only if directory was created or already exists
            if (!CreateDirectoryW(scriptsDir.c_str(), nullptr)) {
                DWORD err = GetLastError();
                logger.LogError(L"Failed to create Scripts directory for DCS: " + dcs->name + L" (error " + std::to_wstring(err) + L")");
                return false;
            }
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

         // -----------------------------------------------------------------
         // Deploy Disco export scripts
         // DiscoExport.lua  → Scripts\Disco\DiscoExport.lua
         // DiscoArguments.lua → Scripts\Disco\DiscoArguments.lua
         // Both live in dcs_scripts\Disco\ in the payload.
         // -----------------------------------------------------------------
         const std::wstring srcDiscoExport    = srcDiscoDir + L"\\Disco\\DiscoExport.lua";
         const std::wstring srcDiscoArguments = srcDiscoDir + L"\\Disco\\DiscoArguments.lua";

         const std::wstring discoDir = scriptsDir + L"\\Disco";

         if (!fileOps.CreateDir(discoDir)) {
             logger.LogError(L"Failed to create Scripts\\Disco for: " + dcs->name);
             return false;
         }

         if (!PathFileExistsW(srcDiscoExport.c_str())) {
             logger.LogError(L"DiscoExport.lua not found in payload at: " + srcDiscoExport);
             return false;
         }
         if (!fileOps.CopyFile(srcDiscoExport, discoDir + L"\\DiscoExport.lua")) {
             logger.LogError(L"Failed to copy DiscoExport.lua for: " + dcs->name);
             return false;
         }

         if (!PathFileExistsW(srcDiscoArguments.c_str())) {
             logger.LogError(L"DiscoArguments.lua not found in payload at: " + srcDiscoArguments);
             return false;
         }
         if (!fileOps.CopyFile(srcDiscoArguments, discoDir + L"\\DiscoArguments.lua")) {
             logger.LogError(L"Failed to copy DiscoArguments.lua for: " + dcs->name);
             return false;
         }
         logger.Log(L"Deployed Disco export scripts to: " + discoDir);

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

    // -------------------------------------------------------------------------
    // Disco firewall rules (added once, not per DCS instance)
    // UDP 7779: inbound telemetry export (DCS -> Disco, DiscoExport.lua sends here)
    // UDP 7780: inbound command import (Disco -> DCS, DCS listens for commands)
    // -------------------------------------------------------------------------
    std::wstring ioPortRulePrefix = L"Disco Flight Assistant Port";
    if (FirewallManager::AddPortRules(
            7779, 7780,
            ioPortRulePrefix,
            L"Allow Disco UDP communication for Disco Flight Assistant")) {
        logger.Log(L"Disco port firewall rules created (UDP 7779/7780)");
        rollback.Push([ioPortRulePrefix]() {
            FirewallManager::RemovePortRules(7779, 7780, ioPortRulePrefix);
        });
    } else {
        logger.LogError(L"Failed to create Disco port firewall rules (non-fatal)");
    }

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
