#include "ui/DiscoModePanel.h"

#include <wx/config.h>

// =============================================================================
//  DiscoModePanel.cpp — UI Spec §6 (Mode tab)
//
//  Vertical sizer proportions (top-down, each unit ≡ 1% of panel height):
//
//    9   — top space                     (100 → 91, above Mode 1 top)
//    8   — Mode 1 row
//    3   — gap
//    8   — Mode 2 row
//    3   — gap
//    8   — Mode 3 row
//    3   — gap
//    8   — Mode 4 row
//    3   — gap
//    8   — Mode 5 row
//    3   — gap
//    8   — Mode 6 row
//    3   — gap  (28 → 25, gap before Banter row)
//    8   — Mode 7 (Banter) row
//    1   — gap  (17 → 16, gap before sub-row)
//    8   — Banter sub-row
//    8   — bottom space
//  ——————
//   100
//
//  Each mode row is a horizontal sizer:
//    [10% spacer | 30% checkbox | 2% gap | 58% description | 0% (no trailing)]
//  Proportions relative to full panel width: 10 + 30 + 2 + 58 = 100.
//
//  Banter sub-row (panel-absolute percentages, see §6.3):
//    [22% spacer | 8% "Less" | 2% gap | 36% slider | 2% gap | 8% "More" | 22%]
//  Total: 22+8+2+36+2+8+22 = 100.
// =============================================================================

namespace disco {

// =============================================================================
//  Helper — build one mode row and attach it to vSizer
// =============================================================================
wxCheckBox* DiscoModePanel::AddModeRow(wxBoxSizer*     vSizer,
                                        const wxString& label,
                                        const wxString& description,
                                        bool            defaultChecked)
{
    auto* checkbox = new wxCheckBox(this, wxID_ANY, label);
    checkbox->SetValue(defaultChecked);
    checkbox->SetFont(MakeBodyBoldFont());

    auto* descLabel = new wxStaticText(this, wxID_ANY, description,
                                       wxDefaultPosition, wxDefaultSize,
                                       wxALIGN_LEFT);

    auto* rowSizer = new wxBoxSizer(wxHORIZONTAL);
    rowSizer->AddStretchSpacer(10);   // 10% left margin
    rowSizer->Add(checkbox,  30, wxALIGN_CENTER_VERTICAL);
    rowSizer->AddStretchSpacer(2);    // 2% gap between checkbox and description
    rowSizer->Add(descLabel, 58, wxALIGN_CENTER_VERTICAL | wxEXPAND);
    // 10+30+2+58 = 100% of panel width

    vSizer->Add(rowSizer, 8, wxEXPAND);

    return checkbox;
}

// =============================================================================
//  Constructor
// =============================================================================
DiscoModePanel::DiscoModePanel(wxWindow* parent, wxWindowID id)
    : wxPanel(parent, id)
{
    auto* vSizer = new wxBoxSizer(wxVERTICAL);

    // Top space (9%)
    vSizer->AddStretchSpacer(9);

    // Modes 1–6 — each row + 3% gap
    m_chkDirect   = AddModeRow(vSizer, "Direct Pilot Control",
                                "Map voice commands directly to individual cockpit controls.",
                                true);
    vSizer->AddStretchSpacer(3);

    m_chkSemiAuto = AddModeRow(vSizer, "Pilot Semi-Automation",
                                "Execute multi-step cockpit sequences from a single intent phrase.",
                                true);
    vSizer->AddStretchSpacer(3);

    m_chkInfo     = AddModeRow(vSizer, "Information Mode",
                                "Query aircraft state and mission data (experimental).",
                                false);
    vSizer->AddStretchSpacer(3);

    m_chkEdu      = AddModeRow(vSizer, "Educational Mode",
                                "Step-by-step instructional guidance through procedures.",
                                false);
    vSizer->AddStretchSpacer(3);

    m_chkWso      = AddModeRow(vSizer, "Direct WSO/RIO Control",
                                "Voice manipulation of back-seat systems and radar.",
                                true);
    vSizer->AddStretchSpacer(3);

    m_chkWsoAuto  = AddModeRow(vSizer, "WSO/RIO Task Automation",
                                "Autonomous multi-step targeting and weapon employment sequences.",
                                true);
    vSizer->AddStretchSpacer(3);

    // Mode 7 — Banter (has intensity sub-row below it)
    m_chkBanter   = AddModeRow(vSizer, "Banter Mode",
                                "Context-aware immersive crew commentary overlay.",
                                true);

    // 1% gap between banter row and its sub-row
    vSizer->AddStretchSpacer(1);

    // — Banter sub-row: Less ──●── More ——————————————————————————————————————
    // Panel-absolute positions: 22% Less(8%) | 2% gap | Slider(36%) | 2% gap | More(8%) | 22%
    m_lessLabel    = new wxStaticText(this, wxID_ANY, "Less",
                                      wxDefaultPosition, wxDefaultSize,
                                      wxALIGN_RIGHT);
    m_banterSlider = new wxSlider(this, wxID_ANY, 50, 0, 100,
                                  wxDefaultPosition, wxDefaultSize,
                                  wxSL_HORIZONTAL);
    m_banterSlider->SetMinSize(wxSize(100, -1));
    m_moreLabel    = new wxStaticText(this, wxID_ANY, "More",
                                      wxDefaultPosition, wxDefaultSize,
                                      wxALIGN_LEFT);

    {
        auto* subRow = new wxBoxSizer(wxHORIZONTAL);
        subRow->AddStretchSpacer(22);
        subRow->Add(m_lessLabel,    8,  wxALIGN_CENTER_VERTICAL);
        subRow->AddStretchSpacer(2);
        subRow->Add(m_banterSlider, 36, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        subRow->AddStretchSpacer(2);
        subRow->Add(m_moreLabel,    8,  wxALIGN_CENTER_VERTICAL);
        subRow->AddStretchSpacer(22);
        vSizer->Add(subRow, 8, wxEXPAND);
    }

    // Bottom space (8%)
    vSizer->AddStretchSpacer(8);

    SetSizer(vSizer);

    // Restore saved preferences
    LoadPreferences();

    // Sync slider enabled state to banter checkbox initial value
    const bool banterOn = m_chkBanter->GetValue();
    m_banterSlider->Enable(banterOn);
    m_lessLabel->Enable(banterOn);
    m_moreLabel->Enable(banterOn);

    // Bind events
    Bind(wxEVT_CHECKBOX, &DiscoModePanel::OnBanterCheck, this,
         m_chkBanter->GetId());

    // Save prefs on any checkbox/slider change
    Bind(wxEVT_CHECKBOX, &DiscoModePanel::OnAnyCheck, this);
    Bind(wxEVT_SLIDER,   &DiscoModePanel::OnBanterSlider, this,
         m_banterSlider->GetId());
}

// =============================================================================
//  Event handlers
// =============================================================================

void DiscoModePanel::OnBanterCheck(wxCommandEvent& evt) {
    const bool on = evt.IsChecked();
    m_banterSlider->Enable(on);
    m_lessLabel->Enable(on);
    m_moreLabel->Enable(on);
    SavePreferences();
    evt.Skip();  // let OnAnyCheck also fire for the same event
}

void DiscoModePanel::OnAnyCheck(wxCommandEvent& /*evt*/) {
    SavePreferences();
}

void DiscoModePanel::OnBanterSlider(wxCommandEvent& /*evt*/) {
    SavePreferences();
}

// =============================================================================
//  Persistence (UI Spec §11.6)
// =============================================================================

void DiscoModePanel::LoadPreferences() {
    wxConfig cfg("Disco", "DiscoFlightAssistant");
    m_chkDirect->SetValue(  cfg.ReadBool("/modes/direct",    true));
    m_chkSemiAuto->SetValue(cfg.ReadBool("/modes/semiauto",  true));
    m_chkInfo->SetValue(    cfg.ReadBool("/modes/info",      false));
    m_chkEdu->SetValue(     cfg.ReadBool("/modes/edu",       false));
    m_chkWso->SetValue(     cfg.ReadBool("/modes/wso",       true));
    m_chkWsoAuto->SetValue( cfg.ReadBool("/modes/wsoauto",   true));
    m_chkBanter->SetValue(  cfg.ReadBool("/modes/banter",    true));
    m_banterSlider->SetValue(
        static_cast<int>(cfg.ReadLong("/modes/banterlevel", 50)));
}

void DiscoModePanel::SavePreferences() const {
    wxConfig cfg("Disco", "DiscoFlightAssistant");
    cfg.Write("/modes/direct",       m_chkDirect->GetValue());
    cfg.Write("/modes/semiauto",     m_chkSemiAuto->GetValue());
    cfg.Write("/modes/info",         m_chkInfo->GetValue());
    cfg.Write("/modes/edu",          m_chkEdu->GetValue());
    cfg.Write("/modes/wso",          m_chkWso->GetValue());
    cfg.Write("/modes/wsoauto",      m_chkWsoAuto->GetValue());
    cfg.Write("/modes/banter",       m_chkBanter->GetValue());
    cfg.Write("/modes/banterlevel",  static_cast<long>(m_banterSlider->GetValue()));
}

// =============================================================================
//  Theme
// =============================================================================

void DiscoModePanel::UpdateTheme(const DiscoTheme& /*theme*/) {
    // All mode panel elements use primary text; no secondary overrides needed.
}

} // namespace disco

