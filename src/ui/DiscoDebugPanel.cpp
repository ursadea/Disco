#include "ui/DiscoDebugPanel.h"

#include <wx/datetime.h>
#include <wx/settings.h>

namespace disco {

DiscoDebugPanel::DiscoDebugPanel(wxWindow* parent, wxWindowID id)
    : wxPanel(parent, id) {
    const int basePt = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT).GetPointSize();
    wxFont monoFont(basePt, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);

    auto* mainSizer = new wxBoxSizer(wxVERTICAL);

    auto* header = new wxStaticText(this, wxID_ANY, "Debug Console");
    header->SetFont(MakeSectionHeaderFont());
    mainSizer->Add(header, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    auto* modeRow = new wxBoxSizer(wxHORIZONTAL);
    auto* modeLbl = new wxStaticText(this, wxID_ANY, "Mode:");
    m_modeChoice = new wxChoice(this, ID_DEBUG_MODE_CHOICE);
    static const wxString kModeNames[] = {
        "-- Select Mode --",
        "Direct Pilot Control",
        "Pilot Semi-Automation",
        "Information Mode",
        "Educational Mode",
        "Direct WSO/RIO Control",
        "WSO/RIO Task Automation",
        "Banter Mode",
    };
    for (const auto& n : kModeNames) {
        m_modeChoice->Append(n);
    }
    m_modeChoice->SetSelection(0);
    modeRow->Add(modeLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    modeRow->Add(m_modeChoice, 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
    mainSizer->Add(modeRow, 0, wxEXPAND | wxALL, 12);

    auto* recvHdr = new wxBoxSizer(wxHORIZONTAL);
    auto* recvLbl = new wxStaticText(this, wxID_ANY, "Received");
    recvLbl->SetFont(MakeSubHeaderFont());
    m_clearReceivedBtn = new wxButton(this, ID_DEBUG_CLEAR_RECEIVED, "Clear");
    m_clearReceivedBtn->SetMinSize(wxSize(60, -1));
    recvHdr->Add(recvLbl, 1, wxALIGN_CENTER_VERTICAL);
    recvHdr->Add(m_clearReceivedBtn, 0, wxALIGN_CENTER_VERTICAL);
    mainSizer->Add(recvHdr, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

    m_receivedText = new wxTextCtrl(this, ID_DEBUG_RECEIVED_TEXTCTRL, wxEmptyString,
        wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
    m_receivedText->SetFont(monoFont);
    mainSizer->Add(m_receivedText, 3, wxEXPAND | wxALL, 12);

    auto* dcsHdr = new wxBoxSizer(wxHORIZONTAL);
    auto* dcsLbl = new wxStaticText(this, wxID_ANY, "DCS-BIOS Code");
    dcsLbl->SetFont(MakeSubHeaderFont());
    m_clearDcsBtn = new wxButton(this, ID_DEBUG_CLEAR_DCSBIOS, "Clear");
    m_clearDcsBtn->SetMinSize(wxSize(60, -1));
    dcsHdr->Add(dcsLbl, 1, wxALIGN_CENTER_VERTICAL);
    dcsHdr->Add(m_clearDcsBtn, 0, wxALIGN_CENTER_VERTICAL);
    mainSizer->Add(dcsHdr, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);

    m_dcsText = new wxTextCtrl(this, ID_DEBUG_DCS_TEXTCTRL, wxEmptyString,
        wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_DONTWRAP | wxHSCROLL);
    m_dcsText->SetFont(monoFont);
    m_dcsText->Enable(false);
    m_clearDcsBtn->Enable(false);
    mainSizer->Add(m_dcsText, 2, wxEXPAND | wxALL, 12);

    auto* ttsRow = new wxBoxSizer(wxHORIZONTAL);
    m_ttsLight = new DiscoStatusLight(this);
    m_ttsLight->SetMinSize(wxSize(14, 14));
    m_ttsLight->SetConnected(false);
    auto* ttsLbl = new wxStaticText(this, wxID_ANY, "TTS");
    m_ttsStatusLabel = new wxStaticText(this, wxID_ANY, "Idle");
    ttsRow->Add(m_ttsLight, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    ttsRow->Add(ttsLbl, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 16);
    ttsRow->Add(m_ttsStatusLabel, 0, wxALIGN_CENTER_VERTICAL);
    mainSizer->Add(ttsRow, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);

    SetSizer(mainSizer);

    Bind(wxEVT_CHOICE, &DiscoDebugPanel::OnModeSelected, this, ID_DEBUG_MODE_CHOICE);
    Bind(wxEVT_BUTTON, &DiscoDebugPanel::OnClearReceived, this, ID_DEBUG_CLEAR_RECEIVED);
    Bind(wxEVT_BUTTON, &DiscoDebugPanel::OnClearDCS, this, ID_DEBUG_CLEAR_DCSBIOS);
}

wxString DiscoDebugPanel::GetTimestamp() const {
    return wxDateTime::Now().Format("[%H:%M:%S]");
}

bool DiscoDebugPanel::IsDCSBIOSMode(int idx) const {
    return idx == 1 || idx == 2 || idx == 5 || idx == 6;
}

void DiscoDebugPanel::OnModeSelected(wxCommandEvent& /*evt*/) {
    const int sel = m_modeChoice->GetSelection();
    m_receivedText->Clear();
    m_dcsText->Clear();
    const bool dcsOn = IsDCSBIOSMode(sel);
    m_dcsText->Enable(dcsOn);
    m_clearDcsBtn->Enable(dcsOn);
}

void DiscoDebugPanel::OnClearReceived(wxCommandEvent& /*evt*/) {
    m_receivedText->Clear();
}

void DiscoDebugPanel::OnClearDCS(wxCommandEvent& /*evt*/) {
    m_dcsText->Clear();
}

void DiscoDebugPanel::AppendReceived(const wxString& text) {
    m_receivedText->AppendText(GetTimestamp() + "  " + text + "\n");
    m_receivedText->ShowPosition(m_receivedText->GetLastPosition());
}

void DiscoDebugPanel::AppendDCSBIOS(const wxString& text) {
    if (!m_dcsText->IsEnabled()) return;
    m_dcsText->AppendText(GetTimestamp() + "  " + text + "\n");
    m_dcsText->ShowPosition(m_dcsText->GetLastPosition());
}

void DiscoDebugPanel::SetTTSActive(bool active) {
    m_ttsLight->SetConnected(active);
    m_ttsStatusLabel->SetLabel(active ? "Speaking" : "Idle");
    m_ttsStatusLabel->SetForegroundColour(active ? wxColour(0, 204, 68) : m_currentTheme.textSecondary);
    m_ttsStatusLabel->Refresh();
}

void DiscoDebugPanel::UpdateTheme(const DiscoTheme& theme) {
    m_currentTheme = theme;

    SetBackgroundColour(theme.background);
    SetForegroundColour(theme.textPrimary);

    m_receivedText->SetBackgroundColour(theme.textboxBg);
    m_receivedText->SetForegroundColour(theme.textPrimary);

    m_dcsText->SetBackgroundColour(theme.textboxBg);
    m_dcsText->SetForegroundColour(theme.textDCS);

    for (wxWindowList::Node* node = GetChildren().GetFirst(); node; node = node->GetNext()) {
        wxWindow* child = node->GetData();
        if (child != m_receivedText && child != m_dcsText) {
            child->SetBackgroundColour(theme.background);
            child->SetForegroundColour(theme.textPrimary);
        }
    }

    const bool ttsActive = m_ttsLight->IsConnected();
    m_ttsStatusLabel->SetForegroundColour(ttsActive ? wxColour(0, 204, 68) : theme.textSecondary);

    Refresh();
    Update();
}

} // namespace disco
