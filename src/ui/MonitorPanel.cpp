#include "ui/MonitorPanel.h"
#include <wx/dcbuffer.h>
#include <wx/dcgraph.h>
#include <wx/graphics.h>
#include <cmath>

// =============================================================================
//  MonitorPanel — Tab 1 implementation (wxWidget_Plan.md Section 5)
// =============================================================================

MonitorPanel::MonitorPanel(wxWindow* parent)
    : wxPanel(parent)
{
    // ── Create components §5.2-5.6 ────────────────────────────────────────────

    // §5.2 Aircraft name display
    m_aircraftLabel = new wxStaticText(this, wxID_ANY, "Searching for DCS...",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    wxFont boldFont = m_aircraftLabel->GetFont();
    boldFont.SetPointSize(14);
    boldFont.SetWeight(wxFONTWEIGHT_BOLD);
    m_aircraftLabel->SetFont(boldFont);
    m_aircraftLabel->SetForegroundColour(wxColour(255, 180, 0));  // Searching state

    // §5.3 Status indicator dots
    wxBoxSizer* statusRow = new wxBoxSizer(wxHORIZONTAL);
    m_dcsStatusDot = new StatusDot(this, "DCS");
    m_micStatusDot = new StatusDot(this, "Mic");
    m_ttsStatusDot = new StatusDot(this, "TTS");
    
    statusRow->Add(m_dcsStatusDot, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 16);
    statusRow->Add(m_micStatusDot, 0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 16);
    statusRow->Add(m_ttsStatusDot, 0, wxALIGN_CENTRE_VERTICAL);

    // §5.6 Mode badge
    m_modeBadge = new wxStaticText(this, wxID_ANY, "PTT MODE",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL | wxBORDER_SIMPLE);
    m_modeBadge->SetBackgroundColour(wxColour(60, 60, 60));
    m_modeBadge->SetForegroundColour(wxColour(255, 220, 50));
    wxFont badgeFont = m_modeBadge->GetFont();
    badgeFont.SetPointSize(9);
    badgeFont.SetWeight(wxFONTWEIGHT_BOLD);
    m_modeBadge->SetFont(badgeFont);

    // §5.4 Listening indicator (animated pulse)
    m_micIndicator = new MicIndicator(this);
    m_micIndicator->SetMinSize(wxSize(-1, 40));

    // §5.5 Transcript log
    m_transcript = new wxTextCtrl(this, wxID_ANY, "",
        wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxHSCROLL);
    
    wxFont monoFont(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    m_transcript->SetFont(monoFont);
    m_transcript->SetBackgroundColour(wxColour(20, 20, 20));
    m_transcript->SetForegroundColour(wxColour(200, 200, 200));

    // ── Layout ────────────────────────────────────────────────────────────────
    auto* mainSizer = new wxBoxSizer(wxVERTICAL);
    mainSizer->Add(m_aircraftLabel, 0, wxEXPAND | wxALL, 8);
    mainSizer->Add(statusRow, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, 8);
    mainSizer->Add(m_modeBadge, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    mainSizer->Add(m_micIndicator, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    mainSizer->Add(m_transcript, 1, wxEXPAND | wxALL, 8);
    
    SetSizer(mainSizer);
}

// =============================================================================
//  Update methods
// =============================================================================

void MonitorPanel::UpdateDCSStatus(bool active) {
    if (m_dcsStatusDot) m_dcsStatusDot->SetState(active);
}

void MonitorPanel::UpdateMicStatus(bool active) {
    if (m_micStatusDot) m_micStatusDot->SetState(active);
}

void MonitorPanel::UpdateTTSStatus(bool active) {
    if (m_ttsStatusDot) m_ttsStatusDot->SetState(active);
}

void MonitorPanel::UpdateAircraft(const wxString& name) {
    if (!m_aircraftLabel) return;
    m_aircraftLabel->SetLabel(name);
    UpdateAircraftState();
}

void MonitorPanel::UpdateAircraftState() {
    // §5.2 Color states based on connection
    if (!m_aircraftLabel) return;
    
    wxString text = m_aircraftLabel->GetLabel();
    if (text.Contains("Searching") || text.Contains("Detecting")) {
        m_aircraftLabel->SetForegroundColour(wxColour(255, 180, 0));  // Orange
    }
    else if (text.Contains("Disconnected") || text.Contains("No Aircraft")) {
        m_aircraftLabel->SetForegroundColour(wxColour(200, 0, 0));    // Red
    }
    else {
        m_aircraftLabel->SetForegroundColour(wxColour(0, 200, 0));    // Green
    }
    m_aircraftLabel->Refresh();
}

void MonitorPanel::UpdateModeBadge(const wxString& mode) {
    if (m_modeBadge) {
        m_modeBadge->SetLabel(mode);
    }
}

void MonitorPanel::SetListening(bool listening) {
    if (m_micIndicator) {
        m_micIndicator->SetListening(listening);
    }
}

void MonitorPanel::AppendTranscript(const wxString& line, TranscriptSide side) {
    if (!m_transcript) return;

    // §5.5 Color coding for speaker
    wxTextAttr attr;
    if (side == TranscriptSide::User) {
        attr.SetTextColour(wxColour(180, 220, 255));   // Light blue for pilot
    }
    else {
        attr.SetTextColour(wxColour(200, 255, 180));   // Light green for Disco
    }

    m_transcript->SetDefaultStyle(attr);
    m_transcript->AppendText(line + "\n");

    // Auto-scroll to bottom
    m_transcript->ShowPosition(m_transcript->GetLastPosition());

    // Trim old lines to prevent unbounded growth
    TrimTranscript();
}

void MonitorPanel::TrimTranscript() {
    if (!m_transcript) return;
    
    int lineCount = m_transcript->GetNumberOfLines();
    if (lineCount > MAX_TRANSCRIPT_LINES) {
        // Remove from top
        int linesToRemove = lineCount - MAX_TRANSCRIPT_LINES;
        long pos = m_transcript->XYToPosition(0, linesToRemove);
        m_transcript->Remove(0, pos);
    }
}

// =============================================================================
//  Event callbacks from MainFrame
// =============================================================================

void MonitorPanel::OnTranscriptUpdate(const wxString& line) {
    // Determine side from prefix
    TranscriptSide side = line.StartsWith("[You]") || line.StartsWith("[Pilot]")
        ? TranscriptSide::User
        : TranscriptSide::Disco;
    AppendTranscript(line, side);
}

void MonitorPanel::OnStatusUpdate(const wxString& status) {
    AppendTranscript("[System] " + status, TranscriptSide::Disco);
}

void MonitorPanel::OnSequenceUpdate(const wxString& update) {
    UpdateModeBadge(update);
}

void MonitorPanel::OnDCSConnectionChange(bool connected) {
    UpdateDCSStatus(connected);
    if (connected) {
        UpdateAircraft("Connected");
    }
    else {
        UpdateAircraft("Disconnected");
    }
}

void MonitorPanel::OnListeningStateChange(bool listening) {
    SetListening(listening);
}

void MonitorPanel::OnASRResult(const wxString& text, float conf) {
    // Show ASR result in transcript with confidence indicator
    wxString msg = wxString::Format("[ASR %.0f%%] %s", conf * 100.0f, text);
    AppendTranscript(msg, TranscriptSide::User);
}

// =============================================================================
//  StatusDot — custom circular indicator widget (§5.3)
// =============================================================================

StatusDot::StatusDot(wxWindow* parent, const wxString& label)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(80, 20))
    , m_label(label)
{
    SetMinSize(wxSize(80, 20));
    Bind(wxEVT_PAINT, &StatusDot::OnPaint, this);
}

void StatusDot::SetState(bool active) {
    if (m_active != active) {
        m_active = active;
        Refresh();
    }
}

void StatusDot::OnPaint(wxPaintEvent& /*evt*/) {
    wxPaintDC dc(this);
    
    // Draw filled circle
    wxColour col = m_active ? wxColour(0, 200, 0) : wxColour(200, 0, 0);
    dc.SetBrush(wxBrush(col));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawCircle(8, 10, 7);
    
    // Draw label text
    dc.SetTextForeground(wxColour(220, 220, 220));
    dc.DrawText(m_label, 20, 2);
}

// =============================================================================
//  MicIndicator — animated pulse indicator (§5.4)
// =============================================================================

MicIndicator::MicIndicator(wxWindow* parent)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize)
{
    SetBackgroundStyle(wxBG_STYLE_PAINT);  // For flicker-free drawing
    SetMinSize(wxSize(-1, 40));

    Bind(wxEVT_PAINT,    &MicIndicator::OnPaint,     this);
    Bind(wxEVT_TIMER,    &MicIndicator::OnAnimTimer, this, ID_ANIM_TIMER);
    Bind(wxEVT_DESTROY, &MicIndicator::OnDestroy, this);

    m_animTimer = new wxTimer(this, ID_ANIM_TIMER);
}

void MicIndicator::OnDestroy(wxWindowDestroyEvent& evt) {
    // wxTimer is not a wxWindow — not freed automatically on window destruction.
    if (m_animTimer) {
        m_animTimer->Stop();
        delete m_animTimer;
        m_animTimer = nullptr;
    }
    evt.Skip();
}

void MicIndicator::SetListening(bool active) {
    if (m_listening == active) return;
    
    m_listening = active;
    if (m_listening) {
        m_phase = 0.0f;
        m_animTimer->Start(33);  // ~30fps animation
    }
    else {
        m_animTimer->Stop();
    }
    Refresh();
}

void MicIndicator::OnAnimTimer(wxTimerEvent& /*evt*/) {
    if (!m_listening) return;
    
    m_phase += 0.1f;
    if (m_phase > 6.28318f) m_phase = 0.0f;  // 2*PI
    Refresh();
}

void MicIndicator::OnPaint(wxPaintEvent& /*evt*/) {
    wxAutoBufferedPaintDC dc(this);
    dc.Clear();

    wxSize sz = GetSize();
    int centerX = sz.x / 2;
    int centerY = sz.y / 2;

    if (!m_listening) {
        dc.SetBrush(wxBrush(wxColour(100, 100, 100)));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawCircle(centerX, centerY, 12);
        return;
    }

    // Create a wxGraphicsContext from the already-open buffered DC.
    // Do NOT wrap dc in a wxGCDC — that would double-acquire the paint DC
    // and crash on the first repaint (GDI handle conflict on destruction).
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc) {
        // GDI+ unavailable — plain fallback
        dc.SetBrush(wxBrush(wxColour(0, 150, 255)));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.DrawCircle(centerX, centerY, 12);
        return;
    }

    float alpha = 0.4f + 0.6f * (0.5f + 0.5f * std::sin(m_phase));
    wxColour pulseColor(0, 180, 255,
                        static_cast<unsigned char>(alpha * 255));

    gc->SetBrush(wxBrush(pulseColor));
    gc->SetPen(*wxTRANSPARENT_PEN);
    gc->DrawEllipse(centerX - 15, centerY - 15, 30, 30);

    gc->SetBrush(wxBrush(wxColour(0, 150, 255)));
    gc->DrawEllipse(centerX - 8, centerY - 8, 16, 16);
}
