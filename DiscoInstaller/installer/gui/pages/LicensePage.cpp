#include "LicensePage.h"
#include "../InstallerTheme.h"
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/radiobut.h>

LicensePage::LicensePage(wxWizard* parent)
    : wxWizardPageSimple(parent) {

    InstallerTheme::ApplyPageStyle(this);

    // Main sizer
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // Title
    wxStaticText* title = new wxStaticText(this, wxID_ANY, L"License Agreement");
    title->SetFont(InstallerTheme::TitleFont());
    title->SetForegroundColour(InstallerTheme::SectionHeaderColor);
    mainSizer->Add(title, 0, wxALL, InstallerTheme::PagePadding);

    // Instructions
    wxStaticText* instructions = new wxStaticText(this, wxID_ANY,
        L"Please read the following license agreement carefully.");
    mainSizer->Add(instructions, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // License text control (read-only)
    wxTextCtrl* licenseText = new wxTextCtrl(this, wxID_ANY, wxEmptyString,
        wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxTE_WORDWRAP);

    // Sample license text (replace with actual license)
    licenseText->SetValue(
        L"MIT License\n\n"
        L"Copyright (c) 2025 Disco Flight Assistant\n\n"
        L"Permission is hereby granted, free of charge, to any person obtaining a copy\n"
        L"of this software and associated documentation files (the \"Software\"), to deal\n"
        L"in the Software without restriction, including without limitation the rights\n"
        L"to use, copy, modify, merge, publish, distribute, sublicense, and/or sell\n"
        L"copies of the Software, and to permit persons to whom the Software is\n"
        L"furnished to do so, subject to the following conditions:\n\n"
        L"The above copyright notice and this permission notice shall be included in all\n"
        L"copies or substantial portions of the Software.\n\n"
        L"THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR\n"
        L"IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,\n"
        L"FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
        L"AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER\n"
        L"LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,\n"
        L"OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
        L"SOFTWARE.");

    mainSizer->Add(licenseText, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Radio buttons for acceptance
    m_acceptRadio = new wxRadioButton(this, wxID_ANY, L"I accept the license agreement",
        wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    m_declineRadio = new wxRadioButton(this, wxID_ANY, L"I do not accept the license agreement");

    m_declineRadio->SetValue(true); // Default to decline

    mainSizer->Add(m_acceptRadio, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);
    mainSizer->Add(m_declineRadio, 0, wxLEFT | wxRIGHT | wxBOTTOM, InstallerTheme::PagePadding);

    // Bind events
    m_acceptRadio->Bind(wxEVT_RADIOBUTTON, &LicensePage::OnRadioButton, this);
    m_declineRadio->Bind(wxEVT_RADIOBUTTON, &LicensePage::OnRadioButton, this);
    Bind(wxEVT_WIZARD_PAGE_SHOWN, &LicensePage::OnPageShown, this);

    SetSizer(mainSizer);
}

void LicensePage::OnPageShown(wxWizardEvent& evt) {
    UpdateNextButton();
}

void LicensePage::OnRadioButton(wxCommandEvent& evt) {
    UpdateNextButton();
}

void LicensePage::UpdateNextButton() {
    // Enable/disable Next button based on acceptance
    wxWindow* nextBtn = GetParent()->FindWindow(wxID_FORWARD);
    if (nextBtn) {
        nextBtn->Enable(m_acceptRadio->GetValue());
    }
}
