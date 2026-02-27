#pragma once

#include <wx/wx.h>
#include <wx/notebook.h>
#include <wx/timer.h>

#include "ui/UIEvents.h"
#include "ui/ui_event_queue.h"
#include "ui/disco_ui_state.h"
#include "ui/disco_theme.h"

// Forward-declare the panel classes; full headers included in MainFrame.cpp
class MonitorPanel;   // global namespace (MonitorPanel.h has no namespace wrapper)

namespace disco {
class ChecklistPanel;
class ConfigPanel;
class DebugPanel;
class DiscoConnectionPanel;
class DiscoModePanel;
class DiscoSoundPanel;
class DiscoDebugPanel;
} // namespace disco

namespace disco {

// =============================================================================
//  MainFrame — the single application window
//
//  Architecture (wxWidget_Plan.md §3 & §4):
//
//    ┌─ MainFrame (wxFrame, wxSTAY_ON_TOP) ──────────────────────────────┐
//    │  wxNotebook                                                        │
//    │    ├─ MonitorPanel   (Tab 1)                                       │
//    │    ├─ ChecklistPanel (Tab 2)                                       │
//    │    ├─ ConfigPanel    (Tab 3)                                       │
//    │    └─ DebugPanel     (Tab 4, --debug only)                        │
//    │  wxTimer (33ms) ──► OnUpdateTimer ──► drain UIEventQueue          │
//    └────────────────────────────────────────────────────────────────────┘
//
//  Thread safety rules:
//    • The UIEventQueue is the ONLY way background threads communicate
//      with the UI.  Never call any wxWindow method from a worker thread.
//    • For urgent updates (transcript lines, checklist state changes) use:
//        wxCommandEvent evt(disco::EVT_TRANSCRIPT_UPDATE);
//        evt.SetString(wxString::FromUTF8(line));
//        wxPostEvent(wxGetApp().GetMainFrame(), evt);   // thread-safe
//    • Non-urgent updates go through UIEventQueue and are drained by the
//      wxTimer at ~30fps.
// =============================================================================
class MainFrame : public wxFrame {
public:
    /// @param queue   Reference to the UIEventQueue owned by DiscoApp.
    ///                Must outlive MainFrame (DiscoApp lifetime guarantee).
    /// @param showDebugTab  Add the Debug tab (pass --debug on command line).
    MainFrame(UIEventQueue&  queue,
              const wxString& title,
              const wxPoint&  pos,
              const wxSize&   size,
              bool            showDebugTab = false);

    ~MainFrame() override;

    // Non-copyable
    MainFrame(const MainFrame&)            = delete;
    MainFrame& operator=(const MainFrame&) = delete;

private:
    // ── wxEvent handlers ─────────────────────────────────────────────────────

    /// Stop the timer and allow wxApp to exit its event loop.
    void OnClose(wxCloseEvent& evt);

    /// Drain UIEventQueue on the main thread (~30fps).  §3.2
    void OnUpdateTimer(wxTimerEvent& evt);

    // ── Urgent event handlers — posted via wxPostEvent from worker threads ──
    //    See wxWidget_Plan.md §3.3

    /// Immediate transcript line (bypasses the 33ms timer).
    void OnTranscriptEvent(wxCommandEvent& evt);

    /// Immediate checklist state change.
    void OnChecklistEvent(wxCommandEvent& evt);

    /// Immediate status message.
    void OnStatusEvent(wxCommandEvent& evt);

    // ── Menu event handlers (Section 3) ──────────────────────────────────────
    void OnMenuExit(wxCommandEvent& evt);
    void OnMenuViewLight(wxCommandEvent& evt);
    void OnMenuViewDark(wxCommandEvent& evt);
    void OnMenuHelp(wxCommandEvent& evt);

    void ApplyThemeToAll();

    // ── UIEvent routing ───────────────────────────────────────────────────────

    /// Dispatch a single UIEvent from the queue to the appropriate panel.
    /// Always called on the main thread (from timer or wxPostEvent handler).
    void DispatchUIEvent(const UIEvent& ev);

    // ── Child widgets ─────────────────────────────────────────────────────────
    wxNotebook*            m_notebook          = nullptr;
    // Spec panels (Sections 4–7)
    DiscoConnectionPanel*  m_connectionPanel   = nullptr;
    DiscoModePanel*        m_modePanel         = nullptr;
    DiscoSoundPanel*       m_soundPanel        = nullptr;
    // Legacy panels — kept for DispatchUIEvent routing (null when not created)
    MonitorPanel*          m_monitorPanel      = nullptr;
    ChecklistPanel*        m_checklistPanel    = nullptr;
    ConfigPanel*           m_configPanel       = nullptr;
    DiscoDebugPanel*       m_debugPanel        = nullptr;

    // ── Timer ─────────────────────────────────────────────────────────────────
    wxTimer*       m_updateTimer     = nullptr;
    static constexpr int ID_UPDATE_TIMER  = wxID_HIGHEST + 1;
    // Menu item IDs (Section 3)
    static constexpr int ID_FILE_EXIT     = wxID_HIGHEST + 2;
    static constexpr int ID_VIEW_LIGHT    = wxID_HIGHEST + 3;
    static constexpr int ID_VIEW_DARK     = wxID_HIGHEST + 4;
    static constexpr int ID_HELP_COMMANDS = wxID_HIGHEST + 5;
    static constexpr int ID_HELP_DOCS     = wxID_HIGHEST + 6;

    // ── State ─────────────────────────────────────────────────────────────────

    /// Reference to the UIEventQueue owned by DiscoApp (never null).
    UIEventQueue& m_uiQueue;

    /// Main-thread UI state mirror — updated as events are dispatched.
    DiscoUIState  m_state;

    // ── Theme (Section 3.2 / Section 8) ──────────────────────────────────────
    DiscoTheme m_theme;
    bool       m_darkMode = false;
};

} // namespace disco
