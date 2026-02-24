#pragma once
#include <wx/wx.h>
#include <wx/timer.h>

// =============================================================================
//  MonitorPanel — Tab 1: live status, transcript, listening indicator
//  Full implementation: wxWidget_Plan.md Section 5
// =============================================================================

// Forward declarations
class StatusDot;
class MicIndicator;

class MonitorPanel : public wxPanel {
public:
    enum class TranscriptSide {
        User,
        Disco
    };

    explicit MonitorPanel(wxWindow* parent);
    ~MonitorPanel() override = default;

    // ── Called by MainFrame::DispatchUIEvent (main thread only) ──────────────
    void OnTranscriptUpdate(const wxString& line);
    void OnStatusUpdate(const wxString& status);
    void OnSequenceUpdate(const wxString& update);
    void OnDCSConnectionChange(bool connected);
    void OnListeningStateChange(bool listening);
    void OnASRResult(const wxString& text, float conf);

    // ── Update methods ────────────────────────────────────────────────────────
    void UpdateDCSStatus(bool active);
    void UpdateMicStatus(bool active);
    void UpdateTTSStatus(bool active);
    void UpdateAircraft(const wxString& name);
    void UpdateModeBadge(const wxString& mode);
    void SetListening(bool listening);
    void AppendTranscript(const wxString& line, TranscriptSide side);

private:
    // ── UI components §5.2-5.6 ────────────────────────────────────────────────
    wxStaticText* m_aircraftLabel = nullptr;
    StatusDot*    m_dcsStatusDot  = nullptr;
    StatusDot*    m_micStatusDot  = nullptr;
    StatusDot*    m_ttsStatusDot  = nullptr;
    wxStaticText* m_modeBadge     = nullptr;
    MicIndicator* m_micIndicator  = nullptr;
    wxTextCtrl*   m_transcript    = nullptr;

    // ── Helpers ───────────────────────────────────────────────────────────────
    void UpdateAircraftState();
    void TrimTranscript();

    static constexpr int MAX_TRANSCRIPT_LINES = 200;
};

// =============================================================================
//  StatusDot — custom indicator widget (§5.3)
// =============================================================================
class StatusDot : public wxPanel {
public:
    StatusDot(wxWindow* parent, const wxString& label);
    void SetState(bool active);

private:
    bool     m_active = false;
    wxString m_label;
    void OnPaint(wxPaintEvent& evt);
};

// =============================================================================
//  MicIndicator — animated pulse indicator (§5.4)
// =============================================================================
class MicIndicator : public wxPanel {
public:
    explicit MicIndicator(wxWindow* parent);
    void SetListening(bool active);

private:
    bool     m_listening = false;
    float    m_phase     = 0.0f;
    wxTimer* m_animTimer = nullptr;

    void OnPaint(wxPaintEvent& evt);
    void OnAnimTimer(wxTimerEvent& evt);
    void OnDestroy(wxWindowDestroyEvent& evt);

    static constexpr int ID_ANIM_TIMER = wxID_HIGHEST + 100;
};
