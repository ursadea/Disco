#include "DependencyChecker.h"
#include <windows.h>

DependencyChecker::VCRedistInfo DependencyChecker::CheckVCRedist2019x64() {
    // Stub implementation
    VCRedistInfo info;
    return info;
}

bool DependencyChecker::InstallBundledVCRedist(const std::wstring& redistExePath) {
    // Stub implementation
    return false;
}
