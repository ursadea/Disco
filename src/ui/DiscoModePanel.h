#pragma once

#include <wx/wx.h>
#include <wx/slider.h>
#include "ui/disco_theme.h"

// =============================================================================
//  DiscoModePanel — Tab 1: operating mode enable/disable (UI Spec §6)
// =============================================================================

namespace disco {

class DiscoModePanel : public wxPanel {
public:
    explicit DiscoModePanel(wxWindow* parent, wxWindowID id = wxID_ANY);

    /// Apply per-element theme overrides after the recursive ApplyTheme pass.
    void UpdateTheme(const DiscoTheme& theme);

    bool IsChecklistEnabled() const {
        return m_chkChecklist && m_chkChecklist->GetValue();
    }

    bool IsSemiAutoEnabled() const {
        return m_chkSemiAuto && m_chkSemiAuto->GetValue();
    }

    bool IsInfoModeEnabled() const {
        return m_chkInfo && m_chkInfo->GetValue();
    }

private:
    // Mode checkboxes (Modes 1–8)
    wxCheckBox* m_chkDirect   = nullptr;  // Mode 1 — Direct Pilot Control
    wxCheckBox* m_chkSemiAuto = nullptr;  // Mode 2 — Pilot Semi-Automation
    wxCheckBox* m_chkInfo     = nullptr;  // Mode 3 — Information Mode
    wxCheckBox* m_chkEdu      = nullptr;  // Mode 4 — Educational Mode
    wxCheckBox* m_chkWso      = nullptr;  // Mode 5 — Direct WSO/RIO Control
    wxCheckBox* m_chkWsoAuto  = nullptr;  // Mode 6 — WSO/RIO Task Automation
    wxCheckBox* m_chkChecklist= nullptr;  // Mode 7 — Interactive Checklists
    wxCheckBox* m_chkBanter   = nullptr;  // Mode 8 — Banter Mode

    // Banter intensity sub-row
    wxStaticText* m_lessLabel    = nullptr;
    wxSlider*     m_banterSlider = nullptr;
    wxStaticText* m_moreLabel    = nullptr;

    void OnBanterCheck(wxCommandEvent& evt);
    void OnAnyCheck(wxCommandEvent& evt);
    void OnBanterSlider(wxCommandEvent& evt);
    void SyncChecklistEnabledToCore();

    void LoadPreferences();
    void SavePreferences() const;

    /// Helper: create one mode row and add it to vSizer.
    /// Returns the created checkbox so the caller can store it.
    wxCheckBox* AddModeRow(wxBoxSizer* vSizer,
                            const wxString& label,
                            const wxString& description,
                            bool            defaultChecked);
};

} // namespace disco
