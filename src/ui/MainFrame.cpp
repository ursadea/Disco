#include "ui/MainFrame.h"

// Pull in the full panel headers here — not in MainFrame.h — so that
// wxWidgets types don't leak into every file that includes MainFrame.h.
#include "ui/MonitorPanel.h"
#include "ui/ChecklistPanel.h"
#include "ui/ConfigPanel.h"
#include "ui/DebugPanel.h"
// Spec panels (Sections 4–7)
#include "ui/DiscoConnectionPanel.h"
#include "ui/DiscoModePanel.h"
#include "ui/DiscoSoundPanel.h"
#include "ui/DiscoDebugPanel.h"

#include <wx/config.h>

// =============================================================================
//  Define the custom cross-thread event types (ONE .cpp only — ODR).
//  Declared in UIEvents.h with wxDECLARE_EVENT.
// =============================================================================
namespace disco {
wxDEFINE_EVENT(EVT_TRANSCRIPT_UPDATE, wxCommandEvent);
wxDEFINE_EVENT(EVT_CHECKLIST_CHANGE,  wxCommandEvent);
wxDEFINE_EVENT(EVT_STATUS_UPDATE,     wxCommandEvent);
} // namespace disco

namespace disco {

// =============================================================================
//  Constructor
// =============================================================================
MainFrame::MainFrame(UIEventQueue&  queue,
                     const wxString& title,
                     const wxPoint&  pos,
                     const wxSize&   size,
                     bool            showDebugTab)
    : wxFrame(nullptr, wxID_ANY, title, pos, size,
              wxDEFAULT_FRAME_STYLE | wxSTAY_ON_TOP)
    , m_uiQueue(queue)
{
    // Section 1: minimum window size 480 × 360 (UI Spec §1)
    SetMinSize(wxSize(480, 360));

    // ── Menu bar (Section 3) ──────────────────────────────────────────────────
    auto* menuBar  = new wxMenuBar();

    auto* fileMenu = new wxMenu();
    fileMenu->Append(ID_FILE_EXIT, "E&xit\tAlt+F4", "Exit the application");
    menuBar->Append(fileMenu, "&File");

    auto* viewMenu = new wxMenu();
    viewMenu->AppendRadioItem(ID_VIEW_LIGHT, "&Light Mode", "Apply Light color palette");
    viewMenu->AppendRadioItem(ID_VIEW_DARK,  "&Dark Mode",  "Apply Dark color palette");
    menuBar->Append(viewMenu, "&View");

    auto* helpMenu = new wxMenu();
    helpMenu->Append(ID_HELP_COMMANDS, "&Commands",      "Show voice command reference");
    helpMenu->Append(ID_HELP_DOCS,     "&Documentation", "Show full documentation");
    menuBar->Append(helpMenu, "&Help");

    SetMenuBar(menuBar);

    // ── Tab control (Section 4) ───────────────────────────────────────────────
    m_notebook = new wxNotebook(this, wxID_ANY,
                                wxDefaultPosition, wxDefaultSize, wxNB_TOP);

    m_connectionPanel = new DiscoConnectionPanel(m_notebook);
    m_modePanel       = new DiscoModePanel(m_notebook);
    m_checklistPanel  = new ChecklistPanel(m_notebook);
    m_soundPanel      = new DiscoSoundPanel(m_notebook);

    m_debugPanel      = new DiscoDebugPanel(m_notebook);

    m_notebook->AddPage(m_connectionPanel, "Connection", true);
    m_notebook->AddPage(m_modePanel,       "Mode",       false);
    m_notebook->AddPage(m_checklistPanel,  "Checklist",  false);
    m_notebook->AddPage(m_soundPanel,      "Sound",      false);
    m_notebook->AddPage(m_debugPanel,      "Debug",      false);

    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_notebook, 1, wxEXPAND);
    SetSizer(sizer);

    // Application icon — guard against missing resource (no .rc embedding = null handle)
    wxIcon appIcon;
    if (appIcon.LoadFile("DiscoInstaller/installer/resources/app_icon.ico", wxBITMAP_TYPE_ICO) && appIcon.IsOk()) {
        SetIcon(appIcon);
    }

    Centre();

    // ── Bind event handlers ───────────────────────────────────────────────────
    Bind(wxEVT_CLOSE_WINDOW, &MainFrame::OnClose, this);

    // Timer drain — fires on the main thread every 33ms (~30fps)
    // wxWidget_Plan.md §3.2
    Bind(wxEVT_TIMER, &MainFrame::OnUpdateTimer, this, ID_UPDATE_TIMER);

    // Urgent cross-thread events — wxPostEvent path  §3.3
    Bind(EVT_TRANSCRIPT_UPDATE, &MainFrame::OnTranscriptEvent, this);
    Bind(EVT_CHECKLIST_CHANGE,  &MainFrame::OnChecklistEvent,  this);
    Bind(EVT_STATUS_UPDATE,     &MainFrame::OnStatusEvent,     this);

    // Menu events (Section 3)
    Bind(wxEVT_MENU, &MainFrame::OnMenuExit,      this, ID_FILE_EXIT);
    Bind(wxEVT_MENU, &MainFrame::OnMenuViewLight, this, ID_VIEW_LIGHT);
    Bind(wxEVT_MENU, &MainFrame::OnMenuViewDark,  this, ID_VIEW_DARK);
    Bind(wxEVT_MENU, &MainFrame::OnMenuHelp,      this, ID_HELP_COMMANDS);
    Bind(wxEVT_MENU, &MainFrame::OnMenuHelp,      this, ID_HELP_DOCS);

    // ── Load and apply theme preference (Section 3.2 / §11.6) ────────────────
    {
        wxConfig config("Disco", "DiscoFlightAssistant");
        wxString themeStr;
        config.Read("/theme", &themeStr, "light");
        m_darkMode = (themeStr == "dark");
    }
    m_theme = m_darkMode ? MakeDarkTheme() : MakeLightTheme();
    if (m_darkMode) {
        GetMenuBar()->Check(ID_VIEW_DARK, true);
    }
    ApplyThemeToAll();

    // ── Start drain timer ─────────────────────────────────────────────────────
    m_updateTimer = new wxTimer(this, ID_UPDATE_TIMER);
    m_updateTimer->Start(33);   // milliseconds between ticks
}

// =============================================================================
//  Destructor
// =============================================================================
MainFrame::~MainFrame() {
    // wxTimer is NOT a wxWindow — it is not destroyed automatically when the
    // parent frame is destroyed.  Delete it explicitly to avoid a leak.
    delete m_updateTimer;
    m_updateTimer = nullptr;
}

// =============================================================================
//  OnClose — user closed the window
// =============================================================================
void MainFrame::OnClose(wxCloseEvent& evt) {
    if (m_updateTimer && m_updateTimer->IsRunning()) {
        m_updateTimer->Stop();
    }
    // evt.Skip() lets wxWidgets destroy the window.
    // Destroying the last top-level window terminates the event loop,
    // after which DiscoApp::OnExit() is called.
    evt.Skip();
}

// =============================================================================
//  OnUpdateTimer — wxWidget_Plan.md §3.2
//  Drains the UIEventQueue on the main thread at ~30fps.
//  Capped at 50 events per tick to prevent UI freezes under heavy load.
// =============================================================================
void MainFrame::OnUpdateTimer(wxTimerEvent& /*evt*/) {
    UIEvent ev;
    int processed = 0;
    int maxPerTick = 50;
    const size_t backlog = m_uiQueue.Size();
    if (backlog > 2000) {
        maxPerTick = 1000;
    } else if (backlog > 500) {
        maxPerTick = 250;
    }

    while (processed < maxPerTick && m_uiQueue.TryPop(ev)) {
        DispatchUIEvent(ev);
        ++processed;
    }
}

// =============================================================================
//  DispatchUIEvent — routes a single UIEvent to the correct panel.
//  Must only be called on the main thread.
// =============================================================================
void MainFrame::DispatchUIEvent(const UIEvent& ev) {
    switch (ev.type) {

        case UIEventType::TRANSCRIPT_UPDATE:
            m_state.AddTranscript(ev.text);
            if (m_monitorPanel)
                m_monitorPanel->OnTranscriptUpdate(wxString::FromUTF8(ev.text));
            break;

        case UIEventType::STATUS_UPDATE:
            if (m_monitorPanel)
                m_monitorPanel->OnStatusUpdate(wxString::FromUTF8(ev.text));
            if (m_debugPanel)
                m_debugPanel->AppendReceived(wxString::FromUTF8("[STATUS] " + ev.text));
            break;

        case UIEventType::CHECKLIST_UPDATE:
            // §6.2 Full checklist state update
            if (ev.checklistState) {
                if (m_checklistPanel)
                    m_checklistPanel->LoadChecklist(*ev.checklistState);
            }
            else {
                // Simple update (legacy path)
                m_state.checklist_current_index = ev.value1;
                m_state.checklist_total_items   = ev.value2;
                if (m_checklistPanel)
                    m_checklistPanel->OnChecklistUpdate(
                        ev.value1, ev.value2, wxString::FromUTF8(ev.text));
            }
            break;

        case UIEventType::SEQUENCE_UPDATE:
            m_state.active_mode = ev.text;
            if (m_monitorPanel)
                m_monitorPanel->OnSequenceUpdate(wxString::FromUTF8(ev.text));
            break;

        case UIEventType::DCS_CONNECTION_CHANGE:
            m_state.dcs_connected = ev.flag;
            if (m_connectionPanel) {
                m_connectionPanel->SetConnected(
                    ev.flag,
                    wxString::FromUTF8(ev.text));
            }
            if (m_monitorPanel) {
                m_monitorPanel->OnDCSConnectionChange(ev.flag);
                // Aircraft name is packed into ev.text when non-empty
                if (!ev.text.empty())
                    m_monitorPanel->UpdateAircraft(wxString::FromUTF8(ev.text));
            }
            break;

        case UIEventType::ASR_CONFIDENCE:
            m_state.last_asr_text       = ev.text;
            m_state.last_asr_confidence = ev.confidence;
            if (m_monitorPanel)
                m_monitorPanel->OnASRResult(
                    wxString::FromUTF8(ev.text), ev.confidence);
            if (m_debugPanel)
                m_debugPanel->AppendReceived(wxString::FromUTF8(ev.text));
            break;

        case UIEventType::INTENT_RESOLVED:
            m_state.AddIntentTrace(ev.text);
            if (m_debugPanel)
                m_debugPanel->AppendReceived(wxString::FromUTF8("[INTENT] " + ev.text));
            break;

        case UIEventType::COMMAND_SENT:
            m_state.AddCommandSent(ev.text);
            if (m_debugPanel)
                m_debugPanel->AppendCommand(wxString::FromUTF8(ev.text));
            break;

        case UIEventType::LATENCY_UPDATE:
            m_state.average_latency_ms = ev.confidence;  // Reused field
            break;

        case UIEventType::TTS_STATE_UPDATE:
            m_state.tts_ready = ev.speaking;
            if (m_monitorPanel)
                m_monitorPanel->UpdateTTSStatus(ev.speaking);
            if (m_debugPanel)
                m_debugPanel->SetTTSActive(ev.speaking);
            break;
    }
}

// =============================================================================
//  Urgent event handlers — wxPostEvent path (§3.3)
//  These run on the main thread; they are safe to call wxWindow methods.
// =============================================================================

void MainFrame::OnTranscriptEvent(wxCommandEvent& evt) {
    if (m_monitorPanel)
        m_monitorPanel->OnTranscriptUpdate(evt.GetString());
}

void MainFrame::OnChecklistEvent(wxCommandEvent& evt) {
    // The string payload is the current challenge text.
    // Section 6 will expand this to carry full checklist state.
    if (m_checklistPanel)
        m_checklistPanel->OnChecklistUpdate(0, 0, evt.GetString());
}

void MainFrame::OnStatusEvent(wxCommandEvent& evt) {
    if (m_monitorPanel)
        m_monitorPanel->OnStatusUpdate(evt.GetString());
}

// =============================================================================
//  Menu event handlers (Section 3)
// =============================================================================

void MainFrame::OnMenuExit(wxCommandEvent& /*evt*/) {
    Close(true);
}

void MainFrame::OnMenuViewLight(wxCommandEvent& /*evt*/) {
    m_darkMode = false;
    m_theme = MakeLightTheme();
    wxConfig config("Disco", "DiscoFlightAssistant");
    config.Write("/theme", wxString("light"));
    ApplyThemeToAll();
}

void MainFrame::OnMenuViewDark(wxCommandEvent& /*evt*/) {
    m_darkMode = true;
    m_theme = MakeDarkTheme();
    wxConfig config("Disco", "DiscoFlightAssistant");
    config.Write("/theme", wxString("dark"));
    ApplyThemeToAll();
}

void MainFrame::OnMenuHelp(wxCommandEvent& /*evt*/) {
    wxMessageBox("Documentation coming soon.",
                 "Disco Flight Assistant",
                 wxOK | wxICON_INFORMATION, this);
}

// =============================================================================
//  ApplyThemeToAll — applies active theme to this frame and all descendants,
//  then calls UpdateTheme on spec panels for secondary-colour overrides (§8)
// =============================================================================
void MainFrame::ApplyThemeToAll() {
    ApplyTheme(this, m_theme);
    if (m_connectionPanel) m_connectionPanel->UpdateTheme(m_theme);
    if (m_modePanel)       m_modePanel->UpdateTheme(m_theme);
    if (m_soundPanel)      m_soundPanel->UpdateTheme(m_theme);
    if (m_debugPanel)      m_debugPanel->UpdateTheme(m_theme);
    Update();
}

} // namespace disco
