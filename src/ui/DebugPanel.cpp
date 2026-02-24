#include "ui/DebugPanel.h"
#include "ui/DiscoApp.h"
#include "core/application.h"
#include "conversation/IntentPipeline.h"
#include <numeric>

namespace disco {

// =============================================================================
//  DebugPanel — Tab 4 implementation (wxWidget_Plan.md Section 8)
// =============================================================================

DebugPanel::DebugPanel(wxWindow* parent)
    : wxPanel(parent)
{
    wxBoxSizer* mainSizer = new wxBoxSizer(wxVERTICAL);

    // §8.2 BIOS Raw Stream
    wxStaticText* biosLabel = new wxStaticText(this, wxID_ANY, "DCS-BIOS Stream:");
    m_biosStream = new wxTextCtrl(this, wxID_ANY, "",
        wxDefaultPosition, wxSize(-1, 150),
        wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
    wxFont monoFont(8, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    m_biosStream->SetFont(monoFont);
    m_biosStream->SetBackgroundColour(wxColour(20, 20, 20));
    m_biosStream->SetForegroundColour(wxColour(150, 150, 150));

    mainSizer->Add(biosLabel, 0, wxLEFT | wxTOP | wxRIGHT, 8);
    mainSizer->Add(m_biosStream, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

    // §8.3 ASR Confidence Display
    wxStaticText* asrLabel = new wxStaticText(this, wxID_ANY, "ASR Confidence:");
    m_asrText = new wxStaticText(this, wxID_ANY, "Recognized: —");
    m_asrScore = new wxGauge(this, wxID_ANY, 100);  // 0-100% progress bar
    m_asrScore->SetMinSize(wxSize(-1, 20));
    m_asrConf = new wxStaticText(this, wxID_ANY, "Confidence: —");

    mainSizer->Add(asrLabel, 0, wxLEFT | wxTOP | wxRIGHT, 8);
    mainSizer->Add(m_asrText, 0, wxLEFT | wxRIGHT, 8);
    mainSizer->Add(m_asrScore, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);
    mainSizer->Add(m_asrConf, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);

    // §8.4 Intent Resolution Trace
    wxStaticText* intentLabel = new wxStaticText(this, wxID_ANY, "Intent Trace:");
    m_intentTrace = new wxTextCtrl(this, wxID_ANY, "",
        wxDefaultPosition, wxSize(-1, 80),
        wxTE_MULTILINE | wxTE_READONLY);
    m_intentTrace->SetFont(monoFont);
    m_intentTrace->SetBackgroundColour(wxColour(20, 20, 20));
    m_intentTrace->SetForegroundColour(wxColour(200, 200, 150));

    mainSizer->Add(intentLabel, 0, wxLEFT | wxTOP | wxRIGHT, 8);
    mainSizer->Add(m_intentTrace, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

    // §8.5 Manual Command Entry
    wxStaticText* cmdLabel = new wxStaticText(this, wxID_ANY, "Manual Command:");
    wxBoxSizer* cmdRow = new wxBoxSizer(wxHORIZONTAL);
    m_cmdEntry = new wxTextCtrl(this, ID_CMD_ENTRY, "",
        wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_sendBtn = new wxButton(this, ID_BTN_SEND_CMD, "Send");
    cmdRow->Add(m_cmdEntry, 1, wxRIGHT, 8);
    cmdRow->Add(m_sendBtn, 0);

    mainSizer->Add(cmdLabel, 0, wxLEFT | wxTOP | wxRIGHT, 8);
    mainSizer->Add(cmdRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);

    // §8.6 Latency Display
    m_latencyLabel = new wxStaticText(this, wxID_ANY, "Avg Latency: — ms");
    mainSizer->Add(m_latencyLabel, 0, wxLEFT | wxTOP | wxRIGHT | wxBOTTOM, 8);

    SetSizer(mainSizer);

    // ── Bind event handlers ───────────────────────────────────────────────────
    Bind(wxEVT_TEXT_ENTER, &DebugPanel::OnSendCommand, this, ID_CMD_ENTRY);
    Bind(wxEVT_BUTTON,     &DebugPanel::OnSendCommand, this, ID_BTN_SEND_CMD);
}

// =============================================================================
//  Event callbacks from MainFrame
// =============================================================================

void DebugPanel::OnASRConfidence(const wxString& text, float confidence) {
    // §8.3 Update ASR confidence display
    if (m_asrText) {
        m_asrText->SetLabel("Recognized: " + text);
    }
    if (m_asrScore) {
        m_asrScore->SetValue(static_cast<int>(confidence * 100.0f));
    }
    if (m_asrConf) {
        m_asrConf->SetLabel(wxString::Format("Confidence: %.1f%%", confidence * 100.0f));
    }
}

void DebugPanel::OnIntentResolved(const wxString& trace) {
    UpdateIntentTrace(trace);
}

void DebugPanel::OnBIOSMessage(const wxString& message) {
    AppendBiosLine(message);
}

// =============================================================================
//  Update methods (§8.2-8.6)
// =============================================================================

void DebugPanel::AppendBiosLine(const wxString& line) {
    if (!m_biosStream) return;
    
    m_biosStream->AppendText(line + "\n");
    m_biosStream->ShowPosition(m_biosStream->GetLastPosition());
    
    TrimBiosStream();
}

void DebugPanel::TrimBiosStream() {
    if (!m_biosStream) return;
    
    int lineCount = m_biosStream->GetNumberOfLines();
    if (lineCount > MAX_BIOS_LINES) {
        int linesToRemove = lineCount - MAX_BIOS_LINES;
        long pos = m_biosStream->XYToPosition(0, linesToRemove);
        m_biosStream->Remove(0, pos);
    }
}

void DebugPanel::UpdateIntentTrace(const wxString& trace) {
    if (!m_intentTrace) return;
    
    // §8.4 Append formatted intent trace line
    m_intentTrace->AppendText(trace + "\n");
    m_intentTrace->ShowPosition(m_intentTrace->GetLastPosition());
    
    TrimIntentTrace();
}

void DebugPanel::TrimIntentTrace() {
    if (!m_intentTrace) return;
    
    int lineCount = m_intentTrace->GetNumberOfLines();
    if (lineCount > MAX_INTENT_LINES) {
        int linesToRemove = lineCount - MAX_INTENT_LINES;
        long pos = m_intentTrace->XYToPosition(0, linesToRemove);
        m_intentTrace->Remove(0, pos);
    }
}

void DebugPanel::UpdateLatency(float latencyMs) {
    // §8.6 Rolling 10-sample average
    m_latencySamples.push_back(latencyMs);
    if (m_latencySamples.size() > MAX_LATENCY_SAMPLES) {
        m_latencySamples.erase(m_latencySamples.begin());
    }
    
    UpdateLatencyDisplay();
}

void DebugPanel::UpdateLatencyDisplay() {
    if (!m_latencyLabel || m_latencySamples.empty()) return;
    
    float avg = std::accumulate(m_latencySamples.begin(), m_latencySamples.end(), 0.0f) 
                / m_latencySamples.size();
    
    m_latencyLabel->SetLabel(wxString::Format("Avg Latency: %.1f ms", avg));
    
    // Color red if latency exceeds 500ms (§8.6)
    if (avg > 500.0f) {
        m_latencyLabel->SetForegroundColour(wxColour(255, 100, 100));
    }
    else {
        m_latencyLabel->SetForegroundColour(wxColour(100, 255, 100));
    }
}

// =============================================================================
//  Manual command entry (§8.5)
// =============================================================================

void DebugPanel::OnSendCommand(wxCommandEvent& /*evt*/) {
    if (!m_cmdEntry) return;

    wxString cmd = m_cmdEntry->GetValue().Trim();
    if (cmd.IsEmpty()) return;

    auto* pipeline = wxGetApp().GetCoreApp().GetIntentPipeline();
    if (pipeline) {
        // Route through the full IntentPipeline exactly as if spoken aloud
        pipeline->InjectCommand(cmd.ToStdString());
    } else {
        // Pipeline unavailable (DCS/audio not initialised) — echo to trace
        UpdateIntentTrace("[Manual] " + cmd + "  (pipeline not available)");
    }

    m_cmdEntry->Clear();
}

} // namespace disco
