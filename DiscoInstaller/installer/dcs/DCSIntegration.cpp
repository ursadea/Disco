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
    const std::wstring srcExportLua     = srcDiscoDir + L"\\DiscoExport.lua";
    const std::wstring srcArgumentsLua  = srcDiscoDir + L"\\DiscoArguments.lua";

    if (!PathFileExistsW(srcExportLua.c_str())) {
        logger.LogError(L"DCS integration: DiscoExport.lua not found in payload at: " + srcExportLua);
        return false;
    }
    if (!PathFileExistsW(srcArgumentsLua.c_str())) {
        logger.LogError(L"DCS integration: DiscoArguments.lua not found in payload at: " + srcArgumentsLua);
        return false;
    }

    ExportLuaEditor editor(logger);
    FileOperations fileOps(rollback, logger);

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

        // Deploy Lua scripts to Scripts\Disco\ so DCS can find them via the
        // dofile() entry written into Export.lua above.
        const std::wstring discoScriptsDir = scriptsDir + L"\\Disco";
        if (!fileOps.CreateDir(discoScriptsDir)) {
            logger.LogError(L"Failed to create Scripts\\Disco directory for: " + dcs->name);
            return false;
        }

         if (!fileOps.CopyFile(srcExportLua, discoScriptsDir + L"\\DiscoExport.lua")) {
             logger.LogError(L"Failed to copy DiscoExport.lua for: " + dcs->name);
             return false;
         }

         if (!fileOps.CopyFile(srcArgumentsLua, discoScriptsDir + L"\\DiscoArguments.lua")) {
             logger.LogError(L"Failed to copy DiscoArguments.lua for: " + dcs->name);
             return false;
         }

         // Lua 5.4 compatible socket DLL + wrapper (replaces DCS built-in for Lua 5.4 compatibility)
         const std::wstring srcSocketDll = srcDiscoDir + L"\\socket.dll";
         const std::wstring srcSocketLua = srcDiscoDir + L"\\socket.lua";
         if (PathFileExistsW(srcSocketDll.c_str())) {
             if (!fileOps.CopyFile(srcSocketDll, discoScriptsDir + L"\\socket.dll")) {
                 logger.LogError(L"Failed to copy socket.dll for: " + dcs->name);
                 return false;
             }
         }
         if (PathFileExistsW(srcSocketLua.c_str())) {
             if (!fileOps.CopyFile(srcSocketLua, discoScriptsDir + L"\\socket.lua")) {
                 logger.LogError(L"Failed to copy socket.lua for: " + dcs->name);
                 return false;
             }
         }

         logger.Log(L"Deployed Disco Lua scripts to: " + discoScriptsDir);

         // -----------------------------------------------------------------
         // Deploy Disco-IO files
         // DiscoIOShim.lua goes into Scripts\DiscoIO\ (its own subdirectory)
         // so it is isolated from other export scripts.
         // F-4E.json goes into Scripts\DiscoIO\data\ where the shim expects it.
         // -----------------------------------------------------------------
         const std::wstring srcDiscoIOShim = srcDiscoDir + L"\\DiscoIOShim.lua";
         const std::wstring srcDiscoIOData = srcDiscoDir + L"\\DiscoIO_F-4E.json";

         const std::wstring discoIODir     = scriptsDir + L"\\DiscoIO";
         const std::wstring discoIODataDir = discoIODir + L"\\data";

         if (!fileOps.CreateDir(discoIODir)) {
             logger.LogError(L"Failed to create Scripts\\DiscoIO for: " + dcs->name);
             return false;
         }

         if (PathFileExistsW(srcDiscoIOShim.c_str())) {
             if (!fileOps.CopyFile(srcDiscoIOShim, discoIODir + L"\\DiscoIOShim.lua")) {
                 logger.LogError(L"Failed to copy DiscoIOShim.lua for: " + dcs->name);
                 return false;
             }
         } else {
             logger.LogError(L"DiscoIOShim.lua not found in payload — Disco-IO will not be active");
         }

         if (PathFileExistsW(srcDiscoIOData.c_str())) {
             if (!fileOps.CreateDir(discoIODataDir)) {
                 logger.LogError(L"Failed to create Scripts\\DiscoIO\\data for: " + dcs->name);
                 return false;
             }
             if (!fileOps.CopyFile(srcDiscoIOData, discoIODataDir + L"\\F-4E.json")) {
                 logger.LogError(L"Failed to copy Disco-IO F-4E.json for: " + dcs->name);
                 return false;
             }
             logger.Log(L"Deployed Disco-IO files to: " + discoIODir);
         } else {
             logger.LogError(L"Disco-IO F-4E.json not found in payload — Disco-IO data unavailable");
         }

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
    // Disco-IO firewall rules (added once, not per DCS instance)
    // UDP 5010: inbound multicast export (DCS -> Disco-IO)
    // UDP 7778: inbound import (Disco-IO -> DCS, DCS listens locally)
    // -------------------------------------------------------------------------
    std::wstring ioPortRulePrefix = L"Disco Flight Assistant Port";
    if (FirewallManager::AddPortRules(
            5010, 7778,
            ioPortRulePrefix,
            L"Allow Disco-IO UDP communication for Disco Flight Assistant")) {
        logger.Log(L"Disco-IO port firewall rules created (UDP 5010/7778)");
        rollback.Push([ioPortRulePrefix]() {
            FirewallManager::RemovePortRules(5010, 7778, ioPortRulePrefix);
        });
    } else {
        logger.LogError(L"Failed to create Disco-IO port firewall rules (non-fatal)");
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
