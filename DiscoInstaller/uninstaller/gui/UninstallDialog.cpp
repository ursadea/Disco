#include "UninstallDialog.h"
#include "UninstallProgressDlg.h"
#include "../engine/UninstallEngine.h"
#include "../engine/InstallLogReader.h"
#include "../../installer/logging/InstallLogger.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/radiobut.h>
#include <wx/button.h>
#include <wx/statbox.h>
#include <wx/msgdlg.h>

UninstallDialog::UninstallDialog(wxWindow* parent, const std::wstring& logPath)
    : wxDialog(parent, wxID_ANY, L"Disco Flight Assistant - Uninstall",
               wxDefaultPosition, wxDefaultSize),
      m_logPath(logPath) {

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, 
        L"Uninstall Disco Flight Assistant");
    wxFont titleFont = title->GetFont();
    titleFont.SetPointSize(14);
    titleFont.SetWeight(wxFONTWEIGHT_BOLD);
    title->SetFont(titleFont);
    mainSizer->Add(title, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 15);

    // Installation info box
    wxStaticBoxSizer* infoBox = new wxStaticBoxSizer(wxVERTICAL, this, L"Installed Version");

    m_versionLabel = new wxStaticText(this, wxID_ANY, L"Version: Loading...");
    infoBox->Add(m_versionLabel, 0, wxALL, 5);

    m_locationLabel = new wxStaticText(this, wxID_ANY, L"Location: Loading...");
    infoBox->Add(m_locationLabel, 0, wxALL, 5);

    mainSizer->Add(infoBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15);

    // Uninstall mode selection
    wxStaticBoxSizer* modeBox = new wxStaticBoxSizer(wxVERTICAL, this, L"Uninstall Options");

    m_completeRadio = new wxRadioButton(this, wxID_ANY, 
        L"Complete Uninstall",
        wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    m_completeRadio->SetValue(true);
    modeBox->Add(m_completeRadio, 0, wxALL, 5);

    wxStaticText* completeDesc = new wxStaticText(this, wxID_ANY,
        L"  Remove all files, settings, and DCS integration");
    wxFont smallFont = completeDesc->GetFont();
    smallFont.SetPointSize(8);
    completeDesc->SetFont(smallFont);
    completeDesc->SetForegroundColour(wxColour(100, 100, 100));
    modeBox->Add(completeDesc, 0, wxLEFT | wxRIGHT | wxBOTTOM, 15);

    m_keepDataRadio = new wxRadioButton(this, wxID_ANY,
        L"Keep User Data");
    modeBox->Add(m_keepDataRadio, 0, wxALL, 5);

    wxStaticText* keepDesc = new wxStaticText(this, wxID_ANY,
        L"  Remove application but keep settings and custom checklists");
    keepDesc->SetFont(smallFont);
    keepDesc->SetForegroundColour(wxColour(100, 100, 100));
    modeBox->Add(keepDesc, 0, wxLEFT | wxRIGHT | wxBOTTOM, 15);

    m_dcsOnlyRadio = new wxRadioButton(this, wxID_ANY,
        L"DCS Integration Only");
    modeBox->Add(m_dcsOnlyRadio, 0, wxALL, 5);

    wxStaticText* dcsDesc = new wxStaticText(this, wxID_ANY,
        L"  Only remove Export.lua entries, keep application installed");
    dcsDesc->SetFont(smallFont);
    dcsDesc->SetForegroundColour(wxColour(100, 100, 100));
    modeBox->Add(dcsDesc, 0, wxLEFT | wxRIGHT | wxBOTTOM, 15);

    mainSizer->Add(modeBox, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15);

    // Buttons
    wxBoxSizer* buttonSizer = new wxBoxSizer(wxHORIZONTAL);

    m_uninstallBtn = new wxButton(this, wxID_ANY, L"Uninstall");
    m_uninstallBtn->Bind(wxEVT_BUTTON, &UninstallDialog::OnUninstall, this);
    buttonSizer->Add(m_uninstallBtn, 0, wxRIGHT, 5);

    m_cancelBtn = new wxButton(this, wxID_CANCEL, L"Cancel");
    m_cancelBtn->Bind(wxEVT_BUTTON, &UninstallDialog::OnCancel, this);
    buttonSizer->Add(m_cancelBtn, 0);

    mainSizer->Add(buttonSizer, 0, wxALIGN_RIGHT | wxALL, 15);

    SetSizer(mainSizer);
    mainSizer->Fit(this);
    SetMinSize(GetSize());
    Centre();

    // Load installation info
    LoadInstalledInfo();
}

void UninstallDialog::LoadInstalledInfo() {
    InstallLogger::InstallRecord record = InstallLogger::ReadLogFile(m_logPath);

    if (record.version.empty()) {
        m_versionLabel->SetLabel(L"Version: Unknown (log file not found)");
        m_locationLabel->SetLabel(L"Location: Unknown");
        m_uninstallBtn->Enable(false);
    } else {
        m_versionLabel->SetLabel(L"Version: " + record.version);
        m_locationLabel->SetLabel(L"Location: " + record.installDir);
    }
}

void UninstallDialog::OnUninstall(wxCommandEvent& evt) {
    // Determine selected mode
    UninstallMode mode = UninstallMode::Complete;
    wxString modeStr = L"completely uninstall";

    if (m_completeRadio->GetValue()) {
        mode = UninstallMode::Complete;
        modeStr = L"completely uninstall";
    } else if (m_keepDataRadio->GetValue()) {
        mode = UninstallMode::KeepUserData;
        modeStr = L"uninstall (keeping user data)";
    } else if (m_dcsOnlyRadio->GetValue()) {
        mode = UninstallMode::DCSIntegrationOnly;
        modeStr = L"remove DCS integration from";
    }

    // Confirmation dialog with NO as default
    int answer = wxMessageBox(
        L"Are you sure you want to " + modeStr + L" Disco Flight Assistant?\n\n"
        L"This action cannot be undone.",
        L"Confirm Uninstall",
        wxYES_NO | wxICON_QUESTION | wxNO_DEFAULT,
        this);

    if (answer != wxYES) {
        return;
    }

    // Disable buttons
    m_uninstallBtn->Enable(false);
    m_cancelBtn->Enable(false);
    m_completeRadio->Enable(false);
    m_keepDataRadio->Enable(false);
    m_dcsOnlyRadio->Enable(false);

    // Create and show progress dialog
    UninstallProgressDlg* progressDlg = new UninstallProgressDlg(this, m_logPath, mode);
    progressDlg->ShowModal();
    progressDlg->Destroy();

    // Close uninstall dialog
    EndModal(wxID_OK);
}

void UninstallDialog::OnCancel(wxCommandEvent& evt) {
    EndModal(wxID_CANCEL);
}
