#pragma once
#include <wx/event.h>

// =============================================================================
//  Disco custom wxCommandEvent types
//
//  These are used for the "urgent path" described in wxWidget_Plan.md §3.3.
//  Background threads (VoiceManager, SequenceRunner, ChecklistManager) post
//  these events directly to MainFrame via wxPostEvent(), bypassing the 33ms
//  timer drain.  wxPostEvent() is thread-safe and makes an internal copy.
//
//  Usage from any worker thread:
//    wxCommandEvent evt(disco::EVT_TRANSCRIPT_UPDATE);
//    evt.SetString(wxString::FromUTF8(line));
//    wxPostEvent(wxGetApp().GetMainFrame(), evt);   // safe from any thread
//
//  Non-urgent updates (BIOS debug stream, latency stats, etc.) are posted
//  via the UIEventQueue and drained every 33ms by the MainFrame timer.
// =============================================================================

namespace disco {

/// Urgent: a new dialog transcript line to display immediately.
wxDECLARE_EVENT(EVT_TRANSCRIPT_UPDATE, wxCommandEvent);

/// Urgent: checklist state changed — MainFrame reloads the checklist panel.
wxDECLARE_EVENT(EVT_CHECKLIST_CHANGE,  wxCommandEvent);

/// General status message (also routed through the timer drain as STATUS_UPDATE).
wxDECLARE_EVENT(EVT_STATUS_UPDATE,     wxCommandEvent);

} // namespace disco
