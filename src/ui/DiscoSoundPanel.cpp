#include "ui/DiscoSoundPanel.h"

#include <wx/config.h>

// Windows MMDevice API for audio device enumeration (UI Spec §11.5)
#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <mmdeviceapi.h>
// PKEY_Device_FriendlyName — {a45c254e-df1c-4efd-8020-67d146a850e0}, pid 14
// Defined inline to avoid INITGUID linkage issues with functiondiscoverykeys_devpkey.h
static const PROPERTYKEY DISCO_PKEY_FriendlyName = {
    {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}},
    14
};
#endif

// =============================================================================
//  DiscoSoundPanel.cpp — UI Spec §7 (Sound tab)
//
//  Layout strategy: two wxStaticBoxSizer groups stacked vertically.
//  Each group uses an inner vertical sizer with two horizontal rows:
//    Row 1 (device):  [5% | label(30%) | 5%gap | choice(58%) | 2%] = ~100% of group
//    Row 2 (volume):  [5% | label(30%) | 5%gap | slider(45%) | 2%gap | readout(11%) | 2%]
//
//  The outer vertical sizer for the panel:
//    4%  — top space
//    40% — Microphone group
//    4%  — gap between groups
//    40% — Speaker group
//    12% — bottom space
//  Total: 4+40+4+40+12 = 100
// =============================================================================

namespace disco {

// =============================================================================
//  Row helpers
// =============================================================================

wxBoxSizer* DiscoSoundPanel::MakeDeviceRow(const wxString& labelText,
                                            wxChoice*       choice)
{
    auto* label = new wxStaticText(this, wxID_ANY, labelText,
                                   wxDefaultPosition, wxDefaultSize,
                                   wxALIGN_LEFT);
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    row->AddStretchSpacer(5);          // 5% left padding
    row->Add(label,  30, wxALIGN_CENTER_VERTICAL);
    row->AddStretchSpacer(5);          // 5% gap
    row->Add(choice, 58, wxEXPAND | wxALIGN_CENTER_VERTICAL);
    row->AddStretchSpacer(2);          // 2% right padding
    // 5+30+5+58+2 = 100
    return row;
}

wxBoxSizer* DiscoSoundPanel::MakeVolumeRow(const wxString& labelText,
                                            wxSlider*       slider,
                                            wxStaticText*   readout)
{
    auto* label = new wxStaticText(this, wxID_ANY, labelText,
                                   wxDefaultPosition, wxDefaultSize,
                                   wxALIGN_LEFT);
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    row->AddStretchSpacer(5);          // 5% left padding
    row->Add(label,   30, wxALIGN_CENTER_VERTICAL);
    row->AddStretchSpacer(5);          // 5% gap
    row->Add(slider,  45, wxEXPAND | wxALIGN_CENTER_VERTICAL);
    row->AddStretchSpacer(2);          // 2% gap
    row->Add(readout, 11, wxALIGN_CENTER_VERTICAL);
    row->AddStretchSpacer(2);          // 2% right padding
    // 5+30+5+45+2+11+2 = 100
    return row;
}

// =============================================================================
//  Constructor
// =============================================================================
DiscoSoundPanel::DiscoSoundPanel(wxWindow* parent, wxWindowID id)
    : wxPanel(parent, id)
{
    // ── Group 1 — Microphone (Input) ─────────────────────────────────────────
    auto* micBox    = new wxStaticBox(this, wxID_ANY, "Microphone (Input)");
    auto* micSizer  = new wxStaticBoxSizer(micBox, wxVERTICAL);

    m_inputDeviceChoice  = new wxChoice(this, wxID_ANY);
    m_inputDeviceChoice->SetMinSize(wxSize(120, -1));

    m_inputVolumeSlider  = new wxSlider(this, wxID_ANY, 80, 0, 100,
                                        wxDefaultPosition, wxDefaultSize,
                                        wxSL_HORIZONTAL);
    m_inputVolumeSlider->SetMinSize(wxSize(100, -1));

    m_inputVolumeReadout = new wxStaticText(this, wxID_ANY, "80%",
                                            wxDefaultPosition, wxDefaultSize,
                                            wxALIGN_RIGHT);

    // Row spacing within the group: 20% top, device row, 18% middle, volume row, 20% bottom
    micSizer->AddStretchSpacer(20);
    micSizer->Add(MakeDeviceRow("Input Device:", m_inputDeviceChoice),
                  20, wxEXPAND);
    micSizer->AddStretchSpacer(18);
    micSizer->Add(MakeVolumeRow("Input Volume:", m_inputVolumeSlider,
                                 m_inputVolumeReadout),
                  20, wxEXPAND);
    micSizer->AddStretchSpacer(22);

    // ── Group 2 — Speaker / Headset (Output) ─────────────────────────────────
    auto* spkBox    = new wxStaticBox(this, wxID_ANY, "Speaker / Headset (Output)");
    auto* spkSizer  = new wxStaticBoxSizer(spkBox, wxVERTICAL);

    m_outputDeviceChoice  = new wxChoice(this, wxID_ANY);
    m_outputDeviceChoice->SetMinSize(wxSize(120, -1));

    m_outputVolumeSlider  = new wxSlider(this, wxID_ANY, 80, 0, 100,
                                         wxDefaultPosition, wxDefaultSize,
                                         wxSL_HORIZONTAL);
    m_outputVolumeSlider->SetMinSize(wxSize(100, -1));

    m_outputVolumeReadout = new wxStaticText(this, wxID_ANY, "80%",
                                             wxDefaultPosition, wxDefaultSize,
                                             wxALIGN_RIGHT);

    spkSizer->AddStretchSpacer(20);
    spkSizer->Add(MakeDeviceRow("Output Device:", m_outputDeviceChoice),
                  20, wxEXPAND);
    spkSizer->AddStretchSpacer(18);
    spkSizer->Add(MakeVolumeRow("Output Volume:", m_outputVolumeSlider,
                                 m_outputVolumeReadout),
                  20, wxEXPAND);
    spkSizer->AddStretchSpacer(22);

    // ── Outer panel sizer ─────────────────────────────────────────────────────
    //  Horizontally centre both groups at ~70% width (15% margins each side)
    auto* vSizer = new wxBoxSizer(wxVERTICAL);
    vSizer->AddStretchSpacer(4);   // top space

    {
        auto* hRow = new wxBoxSizer(wxHORIZONTAL);
        hRow->AddStretchSpacer(15);
        hRow->Add(micSizer, 70, wxEXPAND);
        hRow->AddStretchSpacer(15);
        vSizer->Add(hRow, 40, wxEXPAND);
    }

    vSizer->AddStretchSpacer(4);   // gap between groups

    {
        auto* hRow = new wxBoxSizer(wxHORIZONTAL);
        hRow->AddStretchSpacer(15);
        hRow->Add(spkSizer, 70, wxEXPAND);
        hRow->AddStretchSpacer(15);
        vSizer->Add(hRow, 40, wxEXPAND);
    }

    vSizer->AddStretchSpacer(12);  // bottom space
    // 4+40+4+40+12 = 100

    SetSizer(vSizer);

    // Populate audio device dropdowns
    PopulateDevices();

    // Restore saved preferences
    LoadPreferences();

    // Bind slider events to update readout labels
    Bind(wxEVT_SLIDER, &DiscoSoundPanel::OnInputVolumeSlider,  this,
         m_inputVolumeSlider->GetId());
    Bind(wxEVT_SLIDER, &DiscoSoundPanel::OnOutputVolumeSlider, this,
         m_outputVolumeSlider->GetId());
    Bind(wxEVT_CHOICE, &DiscoSoundPanel::OnDeviceChoice, this);
}

// =============================================================================
//  Audio device enumeration (Windows MMDevice API, UI Spec §11.5)
// =============================================================================
void DiscoSoundPanel::PopulateDevices() {
    // Default entries always present
    m_inputDeviceChoice->Append("System Default");
    m_outputDeviceChoice->Append("System Default");

#ifdef _WIN32
    IMMDeviceEnumerator* pEnum = nullptr;
    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator),
        reinterpret_cast<void**>(&pEnum));
    if (FAILED(hr) || !pEnum) return;

    auto enumEndpoints = [&](EDataFlow flow, wxChoice* choice) {
        IMMDeviceCollection* pColl = nullptr;
        if (FAILED(pEnum->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &pColl)))
            return;
        UINT count = 0;
        pColl->GetCount(&count);
        for (UINT i = 0; i < count; ++i) {
            IMMDevice* pDev = nullptr;
            if (FAILED(pColl->Item(i, &pDev))) continue;
            IPropertyStore* pProps = nullptr;
            if (SUCCEEDED(pDev->OpenPropertyStore(STGM_READ, &pProps))) {
                PROPVARIANT varName;
                PropVariantInit(&varName);
                if (SUCCEEDED(pProps->GetValue(DISCO_PKEY_FriendlyName, &varName))
                    && varName.vt == VT_LPWSTR) {
                    choice->Append(wxString(varName.pwszVal));
                }
                PropVariantClear(&varName);
                pProps->Release();
            }
            pDev->Release();
        }
        pColl->Release();
    };

    enumEndpoints(eCapture, m_inputDeviceChoice);
    enumEndpoints(eRender,  m_outputDeviceChoice);
    pEnum->Release();
#endif
}

// =============================================================================
//  Event handlers
// =============================================================================

void DiscoSoundPanel::OnInputVolumeSlider(wxCommandEvent& /*evt*/) {
    m_inputVolumeReadout->SetLabel(
        wxString::Format("%d%%", m_inputVolumeSlider->GetValue()));
    SavePreferences();
}

void DiscoSoundPanel::OnOutputVolumeSlider(wxCommandEvent& /*evt*/) {
    m_outputVolumeReadout->SetLabel(
        wxString::Format("%d%%", m_outputVolumeSlider->GetValue()));
    SavePreferences();
}

void DiscoSoundPanel::OnDeviceChoice(wxCommandEvent& /*evt*/) {
    SavePreferences();
}

// =============================================================================
//  Persistence (UI Spec §11.6)
// =============================================================================

void DiscoSoundPanel::LoadPreferences() {
    wxConfig cfg("Disco", "DiscoFlightAssistant");

    const int inVol  = static_cast<int>(cfg.ReadLong("/sound/inputVolume",  80));
    const int outVol = static_cast<int>(cfg.ReadLong("/sound/outputVolume", 80));
    const int inDev  = static_cast<int>(cfg.ReadLong("/sound/inputDevice",  0));
    const int outDev = static_cast<int>(cfg.ReadLong("/sound/outputDevice", 0));

    m_inputVolumeSlider->SetValue(inVol);
    m_inputVolumeReadout->SetLabel(wxString::Format("%d%%", inVol));

    m_outputVolumeSlider->SetValue(outVol);
    m_outputVolumeReadout->SetLabel(wxString::Format("%d%%", outVol));

    if (inDev  < static_cast<int>(m_inputDeviceChoice->GetCount()))
        m_inputDeviceChoice->SetSelection(inDev);
    if (outDev < static_cast<int>(m_outputDeviceChoice->GetCount()))
        m_outputDeviceChoice->SetSelection(outDev);
}

void DiscoSoundPanel::SavePreferences() const {
    wxConfig cfg("Disco", "DiscoFlightAssistant");
    cfg.Write("/sound/inputVolume",  static_cast<long>(m_inputVolumeSlider->GetValue()));
    cfg.Write("/sound/outputVolume", static_cast<long>(m_outputVolumeSlider->GetValue()));
    cfg.Write("/sound/inputDevice",  static_cast<long>(m_inputDeviceChoice->GetSelection()));
    cfg.Write("/sound/outputDevice", static_cast<long>(m_outputDeviceChoice->GetSelection()));
}

// =============================================================================
//  Theme
// =============================================================================

void DiscoSoundPanel::UpdateTheme(const DiscoTheme& /*theme*/) {
    // All sound panel elements use primary text; no secondary overrides needed.
}

} // namespace disco

