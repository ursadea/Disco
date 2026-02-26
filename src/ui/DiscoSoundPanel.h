#pragma once

#include <wx/wx.h>
#include <wx/choice.h>
#include <wx/slider.h>
#include <wx/statbox.h>
#include "ui/disco_theme.h"

// =============================================================================
//  DiscoSoundPanel — Tab 2: microphone/speaker device & volume (UI Spec §7)
// =============================================================================

namespace disco {

class DiscoSoundPanel : public wxPanel {
public:
    explicit DiscoSoundPanel(wxWindow* parent, wxWindowID id = wxID_ANY);

    /// Apply per-element theme overrides after the recursive ApplyTheme pass.
    void UpdateTheme(const DiscoTheme& theme);

private:
    // Group 1 — Microphone (Input)
    wxChoice*     m_inputDeviceChoice   = nullptr;  // Element M2
    wxSlider*     m_inputVolumeSlider   = nullptr;  // Element M4
    wxStaticText* m_inputVolumeReadout  = nullptr;  // Element M5

    // Group 2 — Speaker / Headset (Output)
    wxChoice*     m_outputDeviceChoice  = nullptr;  // Element S2
    wxSlider*     m_outputVolumeSlider  = nullptr;  // Element S4
    wxStaticText* m_outputVolumeReadout = nullptr;  // Element S5

    void OnInputVolumeSlider(wxCommandEvent& evt);
    void OnOutputVolumeSlider(wxCommandEvent& evt);
    void OnDeviceChoice(wxCommandEvent& evt);

    /// Enumerate system audio endpoints and populate both wxChoice controls.
    void PopulateDevices();

    void LoadPreferences();
    void SavePreferences() const;

    /// Helper: build a device-row sizer (label + choice) inside a group.
    wxBoxSizer* MakeDeviceRow(const wxString& labelText, wxChoice* choice);

    /// Helper: build a volume-row sizer (label + slider + readout) inside a group.
    wxBoxSizer* MakeVolumeRow(const wxString& labelText,
                               wxSlider*       slider,
                               wxStaticText*   readout);
};

} // namespace disco
