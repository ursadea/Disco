#pragma once
#include <wx/wx.h>
#include <wx/gauge.h>

namespace disco {

// =============================================================================
//  DebugPanel — Tab 4: BIOS stream, ASR confidence, intent trace, manual cmd
//  Full implementation: wxWidget_Plan.md Section 8
//  Visibility: hidden unless --debug flag is passed at launch (§8.1)
// =============================================================================
class DebugPanel : public wxPanel {
public:
    explicit DebugPanel(wxWindow* parent);
    ~DebugPanel() override = default;

    // ── Called by MainFrame::DispatchUIEvent (main thread only) ──────────────
    void OnASRConfidence(const wxString& text, float confidence);
    void OnIntentResolved(const wxString& trace);
    void OnBIOSMessage(const wxString& message);

    // ── Additional update methods (§8.2-8.6) ──────────────────────────────────
    void AppendBiosLine(const wxString& line);
    void UpdateIntentTrace(const wxString& trace);
    void UpdateLatency(float latencyMs);

private:
    // ── Widgets (§8.2-8.6) ────────────────────────────────────────────────────
    wxTextCtrl*   m_biosStream    = nullptr;
    wxStaticText* m_asrText       = nullptr;
    wxGauge*      m_asrScore      = nullptr;
    wxStaticText* m_asrConf       = nullptr;
    wxTextCtrl*   m_intentTrace   = nullptr;
    wxTextCtrl*   m_cmdEntry      = nullptr;
    wxButton*     m_sendBtn       = nullptr;
    wxStaticText* m_latencyLabel  = nullptr;

    // ── State ─────────────────────────────────────────────────────────────────
    std::vector<float> m_latencySamples;  // Rolling 10-sample average
    static constexpr size_t MAX_LATENCY_SAMPLES = 10;
    static constexpr int MAX_BIOS_LINES = 50;
    static constexpr int MAX_INTENT_LINES = 20;

    // ── Event handlers ────────────────────────────────────────────────────────
    void OnSendCommand(wxCommandEvent& evt);

    // ── Helpers ───────────────────────────────────────────────────────────────
    void TrimBiosStream();
    void TrimIntentTrace();
    void UpdateLatencyDisplay();

    // ── Control IDs ───────────────────────────────────────────────────────────
    static constexpr int ID_CMD_ENTRY    = wxID_HIGHEST + 400;
    static constexpr int ID_BTN_SEND_CMD = wxID_HIGHEST + 401;
};

} // namespace disco
