#include "ShortcutManager.h"
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

bool ShortcutManager::CreateShortcut(
    const std::wstring& linkPath,
    const std::wstring& targetPath,
    const std::wstring& arguments,
    const std::wstring& workingDir,
    const std::wstring& description,
    const std::wstring& iconPath,
    int iconIndex) {

    // COM should already be initialized by the application

    IShellLinkW* pShellLink = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_IShellLinkW, reinterpret_cast<void**>(&pShellLink));

    if (FAILED(hr)) {
        return false;
    }

    // Set target path
    hr = pShellLink->SetPath(targetPath.c_str());
    if (FAILED(hr)) {
        pShellLink->Release();
        return false;
    }

    // Set arguments if provided
    if (!arguments.empty()) {
        hr = pShellLink->SetArguments(arguments.c_str());
        if (FAILED(hr)) {
            pShellLink->Release();
            return false;
        }
    }

    // Set working directory if provided
    if (!workingDir.empty()) {
        hr = pShellLink->SetWorkingDirectory(workingDir.c_str());
        if (FAILED(hr)) {
            pShellLink->Release();
            return false;
        }
    }

    // Set description if provided
    if (!description.empty()) {
        hr = pShellLink->SetDescription(description.c_str());
        if (FAILED(hr)) {
            pShellLink->Release();
            return false;
        }
    }

    // Set icon if provided
    if (!iconPath.empty()) {
        hr = pShellLink->SetIconLocation(iconPath.c_str(), iconIndex);
        if (FAILED(hr)) {
            pShellLink->Release();
            return false;
        }
    }

    // Save the shortcut using IPersistFile
    IPersistFile* pPersistFile = nullptr;
    hr = pShellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pPersistFile));
    if (FAILED(hr)) {
        pShellLink->Release();
        return false;
    }

    // Ensure directory exists
    size_t lastSlash = linkPath.find_last_of(L'\\');
    if (lastSlash != std::wstring::npos) {
        std::wstring dir = linkPath.substr(0, lastSlash);
        SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    }

    // Save the file
    hr = pPersistFile->Save(linkPath.c_str(), TRUE);

    pPersistFile->Release();
    pShellLink->Release();

    if (FAILED(hr)) {
        return false;
    }

    return true;
}

bool ShortcutManager::DeleteShortcut(const std::wstring& linkPath) {
    if (!PathFileExistsW(linkPath.c_str())) {
        // Already doesn't exist
        return true;
    }

    return DeleteFileW(linkPath.c_str()) != 0;
}
