#pragma once

#include <string>

// ============================================================================
// DependencyChecker - Verify Visual C++ Redistributable is present
// ============================================================================

class DependencyChecker {
public:
    struct VCRedistInfo {
        bool found = false;
        std::wstring version;
    };

    // Check: HKLM\SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64 → Installed == 1
    static VCRedistInfo CheckVCRedist2019x64();

    // If not found, installer should offer to install bundled VCRedist
    // Bundle vc_redist.x64.exe in resources and run it silently:
    //   vc_redist.x64.exe /quiet /norestart
    static bool InstallBundledVCRedist(const std::wstring& redistExePath);
};
