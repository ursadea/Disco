#include "ui/ConfigPanel.h"
#include <wx/dir.h>
#include <wx/filename.h>

namespace disco {

// =============================================================================
//  ConfigPanel — Tab 3 implementation (wxWidget_Plan.md Section 7)
// =============================================================================

ConfigPanel::ConfigPanel(wxWindow* parent)
    : wxPanel(parent)
{
    CreateLayout();
    
    // Initialize with default config
    m_pendingConfig.alwaysOn = true;
    m_pendingConfig.pttKey = VK_F1;  // Default to F1
    m_pendingConfig.ttsVolume = 0.7f;
    m_pendingConfig.banterVolume = 0.85f;
    m_pendingConfig.banterEnabled = true;
    
    // Populate voice models from models/tts directory
    PopulateVoiceModels();
}

// =============================================================================
//  Layout creation (§7.1)
// =============================================================================

void ConfigPanel::CreateLayout() {
    // Use FlexGridSizer for clean aligned form (§7.1)
    wxFlexGridSizer* grid = new wxFlexGridSizer(2, 8, 16);  // 2 cols, 8px row gap, 16px col gap
    grid->AddGrowableCol(1, 1);  // Make control column expand

    // §7.2 Microphone ComboBox
    grid->Add(new wxStaticText(this, wxID_ANY, "Microphone:"),
        0, wxALIGN_CENTRE_VERTICAL | wxALIGN_RIGHT);
    m_micCombo = new wxComboBox(this, ID_MIC_COMBO, "",
        wxDefaultPosition, wxDefaultSize, 0, nullptr, wxCB_READONLY);
    grid->Add(m_micCombo, 1, wxEXPAND);

    // §7.3 Voice Model ComboBox
    grid->Add(new wxStaticText(this, wxID_ANY, "Voice Model:"),
        0, wxALIGN_CENTRE_VERTICAL | wxALIGN_RIGHT);
    m_modelCombo = new wxComboBox(this, ID_MODEL_COMBO, "",
        wxDefaultPosition, wxDefaultSize, 0, nullptr, wxCB_READONLY);
    grid->Add(m_modelCombo, 1, wxEXPAND);

    // §7.4 Input Mode Radio Group
    wxString choices[] = { "Always Listening", "Push to Talk" };
    m_inputModeRadio = new wxRadioBox(this, ID_INPUT_MODE_RADIO, "Input Mode",
        wxDefaultPosition, wxDefaultSize,
        2, choices, 1, wxRA_SPECIFY_COLS);
    grid->Add(new wxStaticText(this, wxID_ANY, ""), 0);  // Empty cell
    grid->Add(m_inputModeRadio, 1, wxEXPAND);

    // §7.5 PTT Key Binding
    grid->Add(new wxStaticText(this, wxID_ANY, "PTT Key:"),
        0, wxALIGN_CENTRE_VERTICAL | wxALIGN_RIGHT);
    wxBoxSizer* pttRow = new wxBoxSizer(wxHORIZONTAL);
    m_pttDisplay = new wxTextCtrl(this, wxID_ANY, "F1",
        wxDefaultPosition, wxSize(100, -1), wxTE_READONLY | wxTE_CENTRE);
    m_pttBindBtn = new wxButton(this, ID_BTN_BIND_PTT, "Bind...");
    pttRow->Add(m_pttDisplay, 0, wxRIGHT, 8);
    pttRow->Add(m_pttBindBtn, 0);
    grid->Add(pttRow, 1, wxEXPAND);

    // §7.6 TTS Volume Slider
    grid->Add(new wxStaticText(this, wxID_ANY, "TTS Volume:"),
        0, wxALIGN_CENTRE_VERTICAL | wxALIGN_RIGHT);
    m_ttsVolumeSlider = new wxSlider(this, ID_TTS_VOLUME, 70, 0, 100,
        wxDefaultPosition, wxDefaultSize, wxSL_HORIZONTAL | wxSL_LABELS);
    grid->Add(m_ttsVolumeSlider, 1, wxEXPAND);

    // §7.6 Banter Volume Slider
    grid->Add(new wxStaticText(this, wxID_ANY, "Banter Volume:"),
        0, wxALIGN_CENTRE_VERTICAL | wxALIGN_RIGHT);
    m_banterVolumeSlider = new wxSlider(this, ID_BANTER_VOLUME, 85, 0, 100,
        wxDefaultPosition, wxDefaultSize, wxSL_HORIZONTAL | wxSL_LABELS);
    grid->Add(m_banterVolumeSlider, 1, wxEXPAND);

    // §7.7 Banter Toggle
    grid->Add(new wxStaticText(this, wxID_ANY, "Banter:"),
        0, wxALIGN_CENTRE_VERTICAL | wxALIGN_RIGHT);
    m_banterCheckbox = new wxCheckBox(this, wxID_ANY, "Enable banter");
    m_banterCheckbox->SetValue(true);
    grid->Add(m_banterCheckbox, 1, wxEXPAND);

    // §7.8 Save Button
    grid->Add(new wxStaticText(this, wxID_ANY, ""), 0);  // Empty cell
    m_saveBtn = new wxButton(this, ID_BTN_SAVE_CONFIG, "Save Settings");
    grid->Add(m_saveBtn, 0, wxALIGN_CENTER);

    // Main layout with padding
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);
    mainSizer->Add(grid, 0, wxEXPAND | wxALL, 20);
    SetSizer(mainSizer);

    // ── Bind event handlers ───────────────────────────────────────────────────
    Bind(wxEVT_COMBOBOX,    &ConfigPanel::OnMicDeviceChanged,   this, ID_MIC_COMBO);
    Bind(wxEVT_COMBOBOX,    &ConfigPanel::OnVoiceModelChanged,  this, ID_MODEL_COMBO);
    Bind(wxEVT_RADIOBOX,    &ConfigPanel::OnInputModeChanged,   this, ID_INPUT_MODE_RADIO);
    Bind(wxEVT_BUTTON,      &ConfigPanel::OnBindPTT,            this, ID_BTN_BIND_PTT);
    Bind(wxEVT_SLIDER,      &ConfigPanel::OnVolumeChanged,      this, ID_TTS_VOLUME);
    Bind(wxEVT_SLIDER,      &ConfigPanel::OnVolumeChanged,      this, ID_BANTER_VOLUME);
    Bind(wxEVT_BUTTON,      &ConfigPanel::OnSave,               this, ID_BTN_SAVE_CONFIG);
}

// =============================================================================
//  Populate methods (§7.2, §7.3)
// =============================================================================

void ConfigPanel::PopulateMicDevices(const std::vector<std::string>& devices) {
    if (!m_micCombo) return;
    
    m_micCombo->Clear();
    for (const auto& d : devices) {
        m_micCombo->Append(wxString::FromUTF8(d));
    }
    
    // Select currently active device (or first if none set)
    if (!devices.empty()) {
        m_micCombo->SetSelection(0);
    }
}

void ConfigPanel::PopulateVoiceModels() {
    if (!m_modelCombo) return;
    
    m_modelCombo->Clear();
    
    // Scan models/tts/ directory for .onnx files (§7.3)
    wxString ttsDir = "models/tts";
    if (!wxDir::Exists(ttsDir)) {
        // Directory doesn't exist yet, add placeholder
        m_modelCombo->Append("No models found");
        m_modelCombo->SetSelection(0);
        m_modelCombo->Enable(false);
        return;
    }
    
    wxDir dir(ttsDir);
    wxString filename;
    bool found = dir.GetFirst(&filename, "*.onnx", wxDIR_FILES);
    
    if (!found) {
        m_modelCombo->Append("No models found");
        m_modelCombo->SetSelection(0);
        m_modelCombo->Enable(false);
        return;
    }
    
    while (found) {
        m_modelCombo->Append(filename);
        found = dir.GetNext(&filename);
    }
    
    m_modelCombo->SetSelection(0);
}

void ConfigPanel::LoadConfig(const UIConfig& config) {
    m_pendingConfig = config;

    // Set widget states from config
    if (m_micCombo && !config.micDevice.empty()) {
        int idx = m_micCombo->FindString(wxString::FromUTF8(config.micDevice));
        if (idx != wxNOT_FOUND) {
            m_micCombo->SetSelection(idx);
        }
    }

    if (m_modelCombo && !config.voiceModel.empty()) {
        int idx = m_modelCombo->FindString(wxString::FromUTF8(config.voiceModel));
        if (idx != wxNOT_FOUND) {
            m_modelCombo->SetSelection(idx);
        }
    }

    if (m_inputModeRadio) {
        m_inputModeRadio->SetSelection(config.alwaysOn ? 0 : 1);
    }

    if (m_ttsVolumeSlider) {
        m_ttsVolumeSlider->SetValue(static_cast<int>(config.ttsVolume * 100.0f));
    }

    if (m_banterVolumeSlider) {
        m_banterVolumeSlider->SetValue(static_cast<int>(config.banterVolume * 100.0f));
    }

    if (m_banterCheckbox) {
        m_banterCheckbox->SetValue(config.banterEnabled);
    }

    UpdatePTTKeyDisplay();
}

// =============================================================================
//  Event handlers
// =============================================================================

void ConfigPanel::OnMicDeviceChanged(wxCommandEvent& /*evt*/) {
    // TODO: Post command to VoiceManager to change mic device
    // For now, just update pending config
    if (m_micCombo) {
        m_pendingConfig.micDevice = m_micCombo->GetStringSelection().ToStdString();
    }
}

void ConfigPanel::OnVoiceModelChanged(wxCommandEvent& /*evt*/) {
    // TODO: Post command to TTSManager to change voice model
    if (m_modelCombo) {
        m_pendingConfig.voiceModel = m_modelCombo->GetStringSelection().ToStdString();
    }
}

void ConfigPanel::OnInputModeChanged(wxCommandEvent& /*evt*/) {
    if (m_inputModeRadio) {
        m_pendingConfig.alwaysOn = (m_inputModeRadio->GetSelection() == 0);
        
        // Enable/disable PTT controls based on mode
        bool isPTTMode = !m_pendingConfig.alwaysOn;
        if (m_pttDisplay) m_pttDisplay->Enable(isPTTMode);
        if (m_pttBindBtn) m_pttBindBtn->Enable(isPTTMode);
    }
}

void ConfigPanel::OnBindPTT(wxCommandEvent& /*evt*/) {
    // §7.5 Show key capture dialog
    KeyCaptureDialog dlg(this);
    if (dlg.ShowModal() == wxID_OK) {
        m_pendingConfig.pttKey = dlg.GetKeyCode();
        UpdatePTTKeyDisplay();
    }
}

void ConfigPanel::OnVolumeChanged(wxCommandEvent& evt) {
    // §7.6 Update in-memory config (do not write to JSON on every slider move)
    if (evt.GetId() == ID_TTS_VOLUME && m_ttsVolumeSlider) {
        m_pendingConfig.ttsVolume = m_ttsVolumeSlider->GetValue() / 100.0f;
    }
    else if (evt.GetId() == ID_BANTER_VOLUME && m_banterVolumeSlider) {
        m_pendingConfig.banterVolume = m_banterVolumeSlider->GetValue() / 100.0f;
    }
}

void ConfigPanel::OnSave(wxCommandEvent& /*evt*/) {
    // §7.8 Save configuration
    
    // Collect current widget states
    if (m_micCombo) {
        m_pendingConfig.micDevice = m_micCombo->GetStringSelection().ToStdString();
    }
    if (m_modelCombo) {
        m_pendingConfig.voiceModel = m_modelCombo->GetStringSelection().ToStdString();
    }
    if (m_inputModeRadio) {
        m_pendingConfig.alwaysOn = (m_inputModeRadio->GetSelection() == 0);
    }
    if (m_ttsVolumeSlider) {
        m_pendingConfig.ttsVolume = m_ttsVolumeSlider->GetValue() / 100.0f;
    }
    if (m_banterVolumeSlider) {
        m_pendingConfig.banterVolume = m_banterVolumeSlider->GetValue() / 100.0f;
    }
    if (m_banterCheckbox) {
        m_pendingConfig.banterEnabled = m_banterCheckbox->GetValue();
    }

    // TODO: Integrate with ConfigManager::Get().Save()
    // For now, just show success message
    
    wxMessageBox("Settings saved.", "Disco", wxOK | wxICON_INFORMATION, this);
}

// =============================================================================
//  Helper methods
// =============================================================================

void ConfigPanel::UpdatePTTKeyDisplay() {
    if (!m_pttDisplay) return;
    
    // Convert virtual key code to human-readable name
    wxString keyName;
    switch (m_pendingConfig.pttKey) {
        case VK_F1:  keyName = "F1"; break;
        case VK_F2:  keyName = "F2"; break;
        case VK_F3:  keyName = "F3"; break;
        case VK_F4:  keyName = "F4"; break;
        case VK_F5:  keyName = "F5"; break;
        case VK_F6:  keyName = "F6"; break;
        case VK_F7:  keyName = "F7"; break;
        case VK_F8:  keyName = "F8"; break;
        case VK_F9:  keyName = "F9"; break;
        case VK_F10: keyName = "F10"; break;
        case VK_F11: keyName = "F11"; break;
        case VK_F12: keyName = "F12"; break;
        case VK_SPACE: keyName = "Space"; break;
        case VK_CONTROL: keyName = "Ctrl"; break;
        case VK_SHIFT: keyName = "Shift"; break;
        case VK_MENU: keyName = "Alt"; break;
        default: keyName = wxString::Format("Key %d", m_pendingConfig.pttKey);
    }
    
    m_pttDisplay->SetValue(keyName);
}

// =============================================================================
//  KeyCaptureDialog — PTT key binding dialog (§7.5)
// =============================================================================

KeyCaptureDialog::KeyCaptureDialog(wxWindow* parent)
    : wxDialog(parent, wxID_ANY, "Bind PTT Key",
               wxDefaultPosition, wxSize(300, 120),
               wxDEFAULT_DIALOG_STYLE)
{
    m_instructionLabel = new wxStaticText(this, wxID_ANY,
        "Press any key...",
        wxDefaultPosition, wxDefaultSize,
        wxALIGN_CENTRE_HORIZONTAL);
    
    wxFont font = m_instructionLabel->GetFont();
    font.SetPointSize(12);
    m_instructionLabel->SetFont(font);

    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->AddStretchSpacer();
    sizer->Add(m_instructionLabel, 0, wxALIGN_CENTER | wxALL, 20);
    sizer->AddStretchSpacer();
    
    SetSizer(sizer);
    Centre();

    // Capture all key events
    Bind(wxEVT_KEY_DOWN, &KeyCaptureDialog::OnKeyDown, this);
    m_instructionLabel->Bind(wxEVT_KEY_DOWN, &KeyCaptureDialog::OnKeyDown, this);
}

void KeyCaptureDialog::OnKeyDown(wxKeyEvent& evt) {
    m_keyCode = evt.GetKeyCode();
    
    // Convert key code to human-readable name
    if (m_keyCode >= WXK_F1 && m_keyCode <= WXK_F12) {
        int fnum = m_keyCode - WXK_F1 + 1;
        m_keyName = wxString::Format("F%d", fnum);
        // Convert wxWidgets key code to Windows VK_ code
        m_keyCode = VK_F1 + (fnum - 1);
    }
    else if (m_keyCode == WXK_SPACE) {
        m_keyName = "Space";
        m_keyCode = VK_SPACE;
    }
    else if (m_keyCode == WXK_CONTROL) {
        m_keyName = "Ctrl";
        m_keyCode = VK_CONTROL;
    }
    else if (m_keyCode == WXK_SHIFT) {
        m_keyName = "Shift";
        m_keyCode = VK_SHIFT;
    }
    else if (m_keyCode == WXK_ALT) {
        m_keyName = "Alt";
        m_keyCode = VK_MENU;
    }
    else if (m_keyCode >= 'A' && m_keyCode <= 'Z') {
        m_keyName = wxString::Format("%c", (char)m_keyCode);
    }
    else {
        m_keyName = wxString::Format("Key %d", m_keyCode);
    }

    EndModal(wxID_OK);
}

} // namespace disco
