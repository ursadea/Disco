#include "InstallerApp.h"
#include "engine/InstallerConfig.h"
#include "engine/SystemProbe.h"
#include "engine/InstallEngine.h"
#include "logging/InstallLogger.h"
#include "logging/RollbackManager.h"
#include "gui/InstallerWizard.h"
#include "gui/InstallerTheme.h"
#include <wx/wx.h>
#include <windows.h>

wxIMPLEMENT_APP(InstallerApp);

// ============================================================================
// Silent Mode Command Line Parsing
// ============================================================================

struct SilentModeArgs {
    bool silent = false;
    bool noDCS = false;
    std::wstring installDir;
    std::wstring logPath;
};

SilentModeArgs ParseCommandLine() {
    SilentModeArgs args;

    LPWSTR cmdLine = GetCommandLineW();
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(cmdLine, &argc);

    if (!argv) {
        return args;
    }

    for (int i = 1; i < argc; i++) {
        std::wstring arg(argv[i]);

        // Convert to uppercase for case-insensitive comparison
        std::wstring argUpper = arg;
        std::transform(argUpper.begin(), argUpper.end(), argUpper.begin(), ::towupper);

        if (argUpper == L"/S") {
            args.silent = true;
        }
        else if (argUpper == L"/NODCS") {
            args.noDCS = true;
        }
        else if (argUpper.find(L"/D=") == 0) {
            args.installDir = arg.substr(3); // Skip "/D="
        }
        else if (argUpper.find(L"/LOG=") == 0) {
            args.logPath = arg.substr(5); // Skip "/LOG="
        }
    }

    LocalFree(argv);
    return args;
}

bool InstallerApp::OnInit() {
    try {
    return OnInitImpl();
    } catch (const std::exception& ex) {
        wxString msg = wxString::Format(
            L"A fatal error occurred while starting the installer:\n\n%s\n\n"
            L"Check %s\\DiscoInstaller.log for details.",
            wxString(ex.what(), wxConvUTF8),
            wxString(wxGetenv(L"TEMP")));
        wxMessageBox(msg, L"Disco Installer \u2013 Fatal Error",
                     wxOK | wxICON_ERROR);
        return false;
    } catch (...) {
        wxMessageBox(
            L"An unexpected error occurred while starting the installer.\n\n"
            L"Please check %TEMP%\\DiscoInstaller.log for details.",
            L"Disco Installer \u2013 Fatal Error",
            wxOK | wxICON_ERROR);
        return false;
    }
}

// Separated so the outer OnInit() can wrap it cleanly in try/catch.
bool InstallerApp::OnInitImpl() {
    // Initialize COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) {
        wxMessageBox(L"Failed to initialize COM.", L"Fatal Error",
                     wxOK | wxICON_ERROR);
        return false;
    }

    // Parse command line arguments
    SilentModeArgs silentArgs = ParseCommandLine();

    // Determine log path
    std::wstring logPath;
    if (!silentArgs.logPath.empty()) {
        logPath = silentArgs.logPath;
    } else {
        wchar_t tempPath[MAX_PATH];
        GetTempPathW(MAX_PATH, tempPath);
        logPath = std::wstring(tempPath) + L"DiscoInstaller.log";
    }

    // Create logger and rollback manager
    m_logger = new InstallLogger(logPath);
    m_rollback = new RollbackManager();

    // Run SystemProbe
    InstallerConfig config;
    SystemProbe probe;

    m_logger->Log(L"Starting Disco Flight Assistant Installer");
    m_logger->Log(L"Silent mode: " + std::wstring(silentArgs.silent ? L"Yes" : L"No"));
    m_logger->Log(L"Running system probe...");

    if (!probe.Probe(config)) {
        m_logger->LogError(L"System probe failed - system requirements not met");

        if (!silentArgs.silent) {
            wxString errorMsg = L"System requirements not met:\n\n";

            if (!config.isAdmin) {
                errorMsg += L"• Administrator privileges required\n";
            }
            if (!config.isX64) {
                errorMsg += L"• 64-bit Windows required\n";
            }
            if (config.detectedOSVersion.find(L"Unsupported") != std::wstring::npos) {
                errorMsg += L"• Windows 10 or later required\n";
                errorMsg += L"  Detected: " + config.detectedOSVersion + L"\n";
            }

            errorMsg += L"\nThe installer cannot continue.";

            wxMessageBox(errorMsg, L"Disco Flight Assistant Installer",
                         wxOK | wxICON_ERROR);
        }

        delete m_rollback;
        delete m_logger;

        // Exit with error code in silent mode
        if (silentArgs.silent) {
            ExitProcess(1);
        }

        return false;
    }

    m_logger->Log(L"System probe successful:");
    m_logger->Log(L"  OS: " + config.detectedOSVersion);
    m_logger->Log(L"  Admin: " + std::wstring(config.isAdmin ? L"Yes" : L"No"));
    m_logger->Log(L"  x64: " + std::wstring(config.isX64 ? L"Yes" : L"No"));
    m_logger->Log(L"  DCS instances: " + std::to_wstring(config.dcsInstances.size()));

    // ========================================================================
    // Silent Mode Execution
    // ========================================================================

    if (silentArgs.silent) {
        m_logger->Log(L"Running in silent mode");

        // Set install directory from command line or use default
        if (!silentArgs.installDir.empty()) {
            config.installPath = silentArgs.installDir;
            m_logger->Log(L"Custom install directory: " + config.installPath);
        } else {
            // Keep default from SystemProbe
            m_logger->Log(L"Using default install directory: " + config.installPath);
        }

        // DCS integration - skip if /NODCS flag provided
        if (silentArgs.noDCS) {
            m_logger->Log(L"DCS integration disabled by /NODCS flag");
            for (auto& dcs : config.dcsInstances) {
                dcs.selected = false;
            }
        } else {
            // Auto-select all detected DCS instances
            for (auto& dcs : config.dcsInstances) {
                dcs.selected = true;
                m_logger->Log(L"Auto-selected DCS: " + dcs.name);
            }
        }

        // Use default components and shortcuts
        config.components.coreApp = true;
        config.components.voiceEngine = true;
        config.components.documentation = true;
        config.components.devTools = false;

        config.shortcuts.desktopShortcut = true;
        config.shortcuts.startMenuFolder = true;
        config.shortcuts.quickLaunch = false;

        // Run installation engine directly
        m_logger->Log(L"Starting installation engine");

        InstallEngine engine(config, *m_logger, *m_rollback);

        bool success = true;

        success = success && engine.RunPreChecks();
        success = success && engine.RunBackup();
        success = success && engine.RunFileInstallation();
        success = success && engine.RunDCSIntegration();
        success = success && engine.RunSystemIntegration();
        success = success && engine.RunPostInstall();

        if (success) {
            m_logger->Log(L"Silent installation completed successfully");
            config.installationComplete = true;
            m_rollback->Clear(); // Clear rollback on success
        } else {
            m_logger->LogError(L"Silent installation failed");
            m_logger->Log(L"Rolling back changes...");
            m_rollback->Rollback(*m_logger);
        }

        // Cleanup — must happen before process exit so the log is flushed
        // and CoUninitialize is called on the correct thread.
        delete m_rollback;
        m_rollback = nullptr;

        m_logger->WriteLogFile();
        delete m_logger;
        m_logger = nullptr;

        CoUninitialize();

        // Use wxExit() so the wx framework can clean up properly.
        // This invokes OnExit() which is a no-op at this point (resources
        // already freed above) and then terminates the process.
        wxExit();
        return false;
    }

    // ========================================================================
    // GUI Mode Execution
    // ========================================================================

    // Create and run wizard
    InstallerWizard* wizard = new InstallerWizard(nullptr, config, *m_logger, *m_rollback);
    wizard->SetSize(InstallerTheme::WizardSize);
    wizard->Centre();

    bool wizardCompleted = wizard->RunWizard(wizard->GetFirstPage());

    // Capture the launch intent before the wizard (and its pages) are destroyed
    bool shouldLaunch = config.installationComplete && config.launchApplication;
    std::wstring appExePath = config.installPath + L"\\bin\\DiscoFlightAssistant.exe";

    wizard->Destroy();

    m_logger->Log(L"Installer wizard closed");
    m_logger->Log(L"Installation " + std::wstring(config.installationComplete ? L"completed" : L"cancelled"));

    if (shouldLaunch) {
        m_logger->Log(L"Launching application: " + appExePath);
        HINSTANCE result = ShellExecuteW(nullptr, L"open", appExePath.c_str(),
                                         nullptr, nullptr, SW_SHOWNORMAL);
        // ShellExecuteW returns a value > 32 on success.
        if (reinterpret_cast<INT_PTR>(result) <= 32) {
            m_logger->LogWin32Error(L"ShellExecuteW (launch application)",
                                    GetLastError());
            wxMessageBox(
                L"Installation completed, but the application could not be launched.\n\n"
                L"You can start Disco Flight Assistant from the Start Menu or desktop shortcut.",
                L"Disco Flight Assistant",
                wxOK | wxICON_INFORMATION);
        }
    }

    return false; // Return false = no main window loop; wizard was the whole app
}

bool InstallerApp::OnExceptionInMainLoop() {
    // Re-throw to catch below; prevents the default behaviour of silently
    // terminating the SUBSYSTEM:WINDOWS process with no user feedback.
    try {
        throw;
    } catch (const std::exception& ex) {
        wxString msg = wxString::Format(
            L"An unexpected error occurred:\n\n%s",
            wxString(ex.what(), wxConvUTF8));
        wxMessageBox(msg, L"Disco Installer \u2013 Error", wxOK | wxICON_ERROR);
    } catch (...) {
        wxMessageBox(L"An unexpected error occurred.",
                     L"Disco Installer \u2013 Error", wxOK | wxICON_ERROR);
    }
    return false; // false = exit the event loop
}

int InstallerApp::OnExit() {
    // Cleanup
    if (m_rollback) {
        delete m_rollback;
        m_rollback = nullptr;
    }

    if (m_logger) {
        m_logger->WriteLogFile();
        delete m_logger;
        m_logger = nullptr;
    }

    CoUninitialize();

    return 0;
}
