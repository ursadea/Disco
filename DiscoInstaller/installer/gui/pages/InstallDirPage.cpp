#include "InstallDirPage.h"
#include "engine/InstallerConfig.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/dirdlg.h>
#include <wx/msgdlg.h>
#include <windows.h>
#include <shlwapi.h>

InstallDirPage::InstallDirPage(wxWizard* parent, InstallerConfig& config)
    : wxWizardPageSimple(parent), m_config(config) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, L"Installation Location");
    title->SetFont(InstallerTheme::TitleFont());
    title->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(title, 0, wxALL, InstallerTheme::PagePadding);

    // Instructions
    wxStaticText* instructions = new wxStaticText(this, wxID_ANY,
        L"Choose where to install Disco Flight Assistant.");
    mainSizer->Add(instructions, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Destination folder
    wxStaticText* folderLabel = new wxStaticText(this, wxID_ANY, L"Destination Folder:");
    mainSizer->Add(folderLabel, 0, wxLEFT | wxRIGHT, InstallerTheme::PagePadding);

    // Path input and browse button
    wxBoxSizer* pathSizer = new wxBoxSizer(wxHORIZONTAL);
    m_pathCtrl = new wxTextCtrl(this, wxID_ANY, m_config.installPath);
    pathSizer->Add(m_pathCtrl, 1, wxRIGHT, 5);

    wxButton* browseBtn = new wxButton(this, wxID_ANY, L"Browse...");
    browseBtn->Bind(wxEVT_BUTTON, &InstallDirPage::OnBrowse, this);
    pathSizer->Add(browseBtn, 0);

    mainSizer->Add(pathSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Space info
    wxBoxSizer* spaceSizer = new wxBoxSizer(wxHORIZONTAL);

    wxStaticText* requiredLabel = new wxStaticText(this, wxID_ANY, L"Space required:");
    spaceSizer->Add(requiredLabel, 0, wxRIGHT, 10);

    uint64_t requiredMB = m_config.requiredDiskBytes / (1024 * 1024);
    wxStaticText* requiredValue = new wxStaticText(this, wxID_ANY, 
        wxString::Format(L"%llu MB", requiredMB));
    spaceSizer->Add(requiredValue, 0, wxRIGHT, 20);

    wxStaticText* availLabel = new wxStaticText(this, wxID_ANY, L"Space available:");
    spaceSizer->Add(availLabel, 0, wxRIGHT, 10);

    m_spaceAvailLabel = new wxStaticText(this, wxID_ANY, L"Calculating...");
    spaceSizer->Add(m_spaceAvailLabel, 0);

    mainSizer->Add(spaceSizer, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Warning label (initially hidden)
    m_warningLabel = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_warningLabel->SetForegroundColour(*wxRED);
    m_warningLabel->Hide();
    mainSizer->Add(m_warningLabel, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    mainSizer->AddStretchSpacer();

    SetSizer(mainSizer);

    // Bind text change event for real-time validation
    m_pathCtrl->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        ValidatePath(m_pathCtrl->GetValue());
    });

    // Initial validation
    ValidatePath(m_config.installPath);
}

bool InstallDirPage::ValidateAndSave() {
    wxString path = m_pathCtrl->GetValue();

    // Basic checks
    if (path.IsEmpty()) {
        wxMessageBox(L"Please enter an installation directory.", L"Invalid Path",
                     wxOK | wxICON_ERROR, this);
        return false;
    }

    // Check disk space
    std::wstring drivePath = path.ToStdWstring().substr(0, 3);
    ULARGE_INTEGER freeBytesAvailable;
    ULARGE_INTEGER totalBytes;
    ULARGE_INTEGER totalFreeBytes;

    if (GetDiskFreeSpaceExW(drivePath.c_str(), &freeBytesAvailable, &totalBytes, &totalFreeBytes)) {
        if (freeBytesAvailable.QuadPart < m_config.requiredDiskBytes) {
            wxMessageBox(L"Insufficient disk space on the selected drive.",
                        L"Insufficient Space", wxOK | wxICON_ERROR, this);
            return false;
        }
    }

    // Save to config
    m_config.installPath = path.ToStdWstring();
    return true;
}

void InstallDirPage::OnBrowse(wxCommandEvent& evt) {
    wxDirDialog dlg(this, L"Choose Installation Folder",
                    m_pathCtrl->GetValue(),
                    wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);

    if (dlg.ShowModal() == wxID_OK) {
        m_pathCtrl->SetValue(dlg.GetPath());
        ValidatePath(dlg.GetPath());
    }
}

void InstallDirPage::ValidatePath(const wxString& path) {
    m_warningLabel->Hide();
    bool isValid = true;

    if (path.IsEmpty()) {
        m_spaceAvailLabel->SetLabel(L"---");
        UpdateNextButton(false);
        return;
    }

    // Extract drive letter
    std::wstring pathStr = path.ToStdWstring();
    if (pathStr.length() < 3) {
        m_spaceAvailLabel->SetLabel(L"Invalid path");
        m_spaceAvailLabel->SetForegroundColour(*wxRED);
        UpdateNextButton(false);
        return;
    }

    std::wstring drivePath = pathStr.substr(0, 3);

    // 1. Get disk space via GetDiskFreeSpaceExW
    ULARGE_INTEGER freeBytesAvailable;
    ULARGE_INTEGER totalBytes;
    ULARGE_INTEGER totalFreeBytes;

    if (GetDiskFreeSpaceExW(drivePath.c_str(), &freeBytesAvailable, &totalBytes, &totalFreeBytes)) {
        uint64_t availMB = freeBytesAvailable.QuadPart / (1024 * 1024);
        uint64_t availGB = availMB / 1024;

        // 6. Update label with human-readable free space
        wxString spaceStr;
        if (availGB > 1) {
            spaceStr = wxString::Format(L"%.1f GB", static_cast<double>(availMB) / 1024.0);
        } else {
            spaceStr = wxString::Format(L"%llu MB", availMB);
        }

        // 2. Compare available bytes against required
        if (freeBytesAvailable.QuadPart >= m_config.requiredDiskBytes) {
            spaceStr += L" \u2713";
            m_spaceAvailLabel->SetForegroundColour(*wxBLACK);
        } else {
            spaceStr += L" \u2717 Insufficient";
            m_spaceAvailLabel->SetForegroundColour(*wxRED);
            isValid = false;
        }

        m_spaceAvailLabel->SetLabel(spaceStr);
    } else {
        m_spaceAvailLabel->SetLabel(L"Cannot determine");
        m_spaceAvailLabel->SetForegroundColour(*wxRED);
        isValid = false;
    }

    // 3. Verify write permission by creating a temp file
    if (isValid && PathFileExistsW(pathStr.c_str())) {
        std::wstring testFile = pathStr + L"\\.disco_write_test";

        HANDLE h = CreateFileW(
            testFile.c_str(),
            GENERIC_WRITE,
            0,
            nullptr,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
            nullptr);

        if (h == INVALID_HANDLE_VALUE) {
            m_warningLabel->SetLabel(L"\u26A0 Warning: Cannot write to this directory. Installation may fail.");
            m_warningLabel->SetForegroundColour(wxColour(255, 128, 0)); // Orange
            m_warningLabel->Show();
            // Don't block installation, just warn
        } else {
            CloseHandle(h); // File auto-deleted due to FILE_FLAG_DELETE_ON_CLOSE
        }
    }

    // 4. Check if path is inside DCS directory (warn, don't block)
    for (const auto& dcs : m_config.dcsInstances) {
        if (pathStr.find(dcs.installPath) == 0 || pathStr.find(dcs.savedGamesPath) == 0) {
            m_warningLabel->SetLabel(L"⚠ Warning: Installing inside a DCS directory is not recommended.");
            m_warningLabel->SetForegroundColour(wxColour(255, 128, 0)); // Orange
            m_warningLabel->Show();
            // Don't set isValid = false; this is just a warning
            break;
        }
    }

    // 5. Enable/disable Next button based on validity
    UpdateNextButton(isValid);

    Layout();
}

void InstallDirPage::UpdateNextButton(bool enabled) {
    wxWindow* nextBtn = GetParent()->FindWindow(wxID_FORWARD);
    if (nextBtn) {
        nextBtn->Enable(enabled);
    }
}
