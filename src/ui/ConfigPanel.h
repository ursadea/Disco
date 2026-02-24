#pragma once
#include <wx/wx.h>
#include <wx/radiobut.h>
#include <wx/slider.h>
#include <vector>
#include "ui/disco_ui_state.h"

namespace disco {

// Forward declaration
class KeyCaptureDialog;

// =============================================================================
//  ConfigPanel — Tab 3: mic selector, voice model, PTT, volume sliders
//  Full implementation: wxWidget_Plan.md Section 7
// =============================================================================
class ConfigPanel : public wxPanel {
public:
    explicit ConfigPanel(wxWindow* parent);
    ~ConfigPanel() override = default;

    // ── Public API for populating controls ────────────────────────────────────
    void PopulateMicDevices(const std::vector<std::string>& devices);
    void PopulateVoiceModels();
    void LoadConfig(const UIConfig& config);

private:
    // ── Widgets (§7.2-7.7) ────────────────────────────────────────────────────
    wxComboBox*  m_micCombo           = nullptr;
    wxComboBox*  m_modelCombo         = nullptr;
    wxRadioBox*  m_inputModeRadio     = nullptr;
    wxTextCtrl*  m_pttDisplay         = nullptr;
    wxButton*    m_pttBindBtn         = nullptr;
    wxSlider*    m_ttsVolumeSlider    = nullptr;
    wxSlider*    m_banterVolumeSlider = nullptr;
    wxCheckBox*  m_banterCheckbox     = nullptr;
    wxButton*    m_saveBtn            = nullptr;

    // ── Config state ──────────────────────────────────────────────────────────
    UIConfig m_pendingConfig;

    // ── Event handlers ────────────────────────────────────────────────────────
    void OnMicDeviceChanged(wxCommandEvent& evt);
    void OnVoiceModelChanged(wxCommandEvent& evt);
    void OnInputModeChanged(wxCommandEvent& evt);
    void OnBindPTT(wxCommandEvent& evt);
    void OnVolumeChanged(wxCommandEvent& evt);
    void OnSave(wxCommandEvent& evt);

    // ── Helper methods ────────────────────────────────────────────────────────
    void CreateLayout();
    void UpdatePTTKeyDisplay();

    // ── Control IDs ───────────────────────────────────────────────────────────
    static constexpr int ID_MIC_COMBO         = wxID_HIGHEST + 300;
    static constexpr int ID_MODEL_COMBO       = wxID_HIGHEST + 301;
    static constexpr int ID_INPUT_MODE_RADIO  = wxID_HIGHEST + 302;
    static constexpr int ID_BTN_BIND_PTT      = wxID_HIGHEST + 303;
    static constexpr int ID_BTN_SAVE_CONFIG   = wxID_HIGHEST + 304;
    static constexpr int ID_TTS_VOLUME        = wxID_HIGHEST + 305;
    static constexpr int ID_BANTER_VOLUME     = wxID_HIGHEST + 306;
};

// =============================================================================
//  KeyCaptureDialog — captures a keypress for PTT binding (§7.5)
// =============================================================================
class KeyCaptureDialog : public wxDialog {
public:
    explicit KeyCaptureDialog(wxWindow* parent);

    wxString GetKeyName() const { return m_keyName; }
    int GetKeyCode() const { return m_keyCode; }

private:
    void OnKeyDown(wxKeyEvent& evt);

    wxString m_keyName;
    int m_keyCode = 0;
    wxStaticText* m_instructionLabel = nullptr;
};

} // namespace disco
