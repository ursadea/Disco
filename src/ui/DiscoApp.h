#pragma once

#include <wx/wx.h>
#include <memory>

#include "ui/ui_event_queue.h"

// Forward declarations — avoid pulling disco:: headers into wx include chain
namespace disco {
class Application;
class MainFrame;
} // namespace disco

// =============================================================================
//  DiscoApp — wxWidgets application entry point  (wxWidget_Plan.md §2)
//
//  Replaces the old int main() in DiscoFlightAssistant.cpp.
//  wxIMPLEMENT_APP(DiscoApp) in DiscoApp.cpp provides WinMain / main.
//
//  Ownership model:
//    DiscoApp owns  ──► disco::Application  (core lifecycle)
//    DiscoApp owns  ──► disco::UIEventQueue (shared queue)
//    wx owns        ──► MainFrame           (destroyed when user closes window)
//
//  Posting urgent events from worker threads (§3.3):
//    wxCommandEvent evt(disco::EVT_TRANSCRIPT_UPDATE);
//    evt.SetString(wxString::FromUTF8(line));
//    wxPostEvent(wxGetApp().GetMainFrame(), evt);   // thread-safe
// =============================================================================
class DiscoApp : public wxApp {
public:
    /// Called by wxWidgets before the event loop starts.
    /// Initialises disco::Application and creates MainFrame.
    bool OnInit() override;
    int  OnExit() override;

    // Called by wxWidgets when a C++ exception escapes an event handler.
    // Returning false exits the event loop; our override shuts down threads
    // before exit so no stray processes are left running.
    // Guard: wxUSE_EXCEPTIONS is 0 when MSVC compiles without /EHsc
    // (_CPPUNWIND not defined), so these virtuals don't exist in the base class.
#if wxUSE_EXCEPTIONS
    bool OnExceptionInMainLoop() override;

    // Called when an exception escapes OnInit() or the event loop and is
    // not caught by OnExceptionInMainLoop().  Last-chance cleanup.
    void OnUnhandledException() override;
#endif // wxUSE_EXCEPTIONS

    // ── Accessors used by worker threads ─────────────────────────────────────

    /// Returns a pointer to MainFrame for use with wxPostEvent().
    /// Reading this pointer from any thread is safe: it is set once in
    /// OnInit() and never changed until OnExit() where threads are already
    /// stopped.
    disco::MainFrame* GetMainFrame() const { return m_mainFrame; }

    /// Returns a reference to the shared UIEventQueue.
    /// Worker threads call m_uiQueue.Push(event) directly.
    disco::UIEventQueue& GetUIEventQueue() { return m_uiQueue; }

    /// Returns a reference to the core Application object.
    /// Used by UI panels that need to reach sequencing managers.
    disco::Application& GetCoreApp();

private:
    std::unique_ptr<disco::Application> m_coreApp;
    disco::UIEventQueue                 m_uiQueue;
    disco::MainFrame*                   m_mainFrame = nullptr; // owned by wx
};

wxDECLARE_APP(DiscoApp);
