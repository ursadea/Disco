#pragma once
#include <wx/wx.h>
#include <wx/scrolwin.h>
#include "ui/disco_ui_state.h"

namespace disco {

// =============================================================================
//  ChecklistPanel — Tab 2: visual checklist progress
//  Full implementation: wxWidget_Plan.md Section 6
// =============================================================================
class ChecklistPanel : public wxPanel {
public:
    explicit ChecklistPanel(wxWindow* parent);
    ~ChecklistPanel() override = default;

    // ── Called by MainFrame::DispatchUIEvent (main thread only) ──────────────
    void OnChecklistUpdate(int currentIndex, int totalItems, const wxString& challenge);
    void OnChecklistClear();

    /// Load and display a full checklist (§6.2)
    void LoadChecklist(const ChecklistUIState& state);

private:
    // ── Idle state widgets (§6.1) ─────────────────────────────────────────────
    wxStaticText*   m_idleLabel      = nullptr;

    // ── Active checklist widgets (§6.2) ───────────────────────────────────────
    wxStaticText*   m_checklistName  = nullptr;
    wxScrolledWindow* m_scrollPanel  = nullptr;
    wxBoxSizer*     m_itemSizer      = nullptr;
    wxButton*       m_abortBtn       = nullptr;

    // ── Layout containers ─────────────────────────────────────────────────────
    wxBoxSizer*     m_mainSizer      = nullptr;

    // ── Event handlers ────────────────────────────────────────────────────────
    void OnAbortChecklist(wxCommandEvent& evt);

    // ── Helpers ───────────────────────────────────────────────────────────────
    void ShowIdleState();
    void ShowActiveState();

    static constexpr int ID_BTN_ABORT = wxID_HIGHEST + 200;
};

} // namespace disco
