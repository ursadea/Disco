#include "ui/ChecklistPanel.h"
#include "ui/DiscoApp.h"
#include "core/application.h"
#include "sequencing/ChecklistManager.h"

namespace disco {

// =============================================================================
//  ChecklistPanel — Tab 2 implementation (wxWidget_Plan.md Section 6)
// =============================================================================

ChecklistPanel::ChecklistPanel(wxWindow* parent)
    : wxPanel(parent)
{
    m_mainSizer = new wxBoxSizer(wxVERTICAL);

    // §6.1 Idle state label
    m_idleLabel = new wxStaticText(this, wxID_ANY,
        "No checklist running.\nSay: 'Run landing checklist'",
        wxDefaultPosition, wxDefaultSize,
        wxALIGN_CENTRE_HORIZONTAL);
    wxFont idleFont = m_idleLabel->GetFont();
    idleFont.SetPointSize(11);
    m_idleLabel->SetFont(idleFont);
    m_idleLabel->SetForegroundColour(wxColour(150, 150, 150));

    // §6.2 Active checklist widgets
    m_checklistName = new wxStaticText(this, wxID_ANY, "",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    wxFont nameFont = m_checklistName->GetFont();
    nameFont.SetPointSize(12);
    nameFont.SetWeight(wxFONTWEIGHT_BOLD);
    m_checklistName->SetFont(nameFont);

    // Scrollable panel for checklist items
    m_scrollPanel = new wxScrolledWindow(this, wxID_ANY,
        wxDefaultPosition, wxDefaultSize,
        wxVSCROLL | wxBORDER_SUNKEN);
    m_scrollPanel->SetScrollRate(0, 10);  // Vertical scrolling only
    
    m_itemSizer = new wxBoxSizer(wxVERTICAL);
    m_scrollPanel->SetSizer(m_itemSizer);

    // Abort button
    m_abortBtn = new wxButton(this, ID_BTN_ABORT, "Abort Checklist");
    m_abortBtn->SetForegroundColour(wxColour(255, 100, 100));
    Bind(wxEVT_BUTTON, &ChecklistPanel::OnAbortChecklist, this, ID_BTN_ABORT);

    // Layout - initially showing idle state
    m_mainSizer->AddStretchSpacer();
    m_mainSizer->Add(m_idleLabel, 0, wxALIGN_CENTER | wxALL, 20);
    m_mainSizer->AddStretchSpacer();
    
    // Active state widgets are hidden initially
    m_mainSizer->Add(m_checklistName, 0, wxEXPAND | wxALL, 12);
    m_mainSizer->Add(m_scrollPanel, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
    m_mainSizer->Add(m_abortBtn, 0, wxALIGN_CENTER | wxBOTTOM, 12);

    SetSizer(m_mainSizer);
    
    // Start in idle state
    ShowIdleState();
}

// =============================================================================
//  State switching
// =============================================================================

void ChecklistPanel::ShowIdleState() {
    if (m_idleLabel) m_idleLabel->Show();
    if (m_checklistName) m_checklistName->Hide();
    if (m_scrollPanel) m_scrollPanel->Hide();
    if (m_abortBtn) m_abortBtn->Hide();
    Layout();
}

void ChecklistPanel::ShowActiveState() {
    if (m_idleLabel) m_idleLabel->Hide();
    if (m_checklistName) m_checklistName->Show();
    if (m_scrollPanel) m_scrollPanel->Show();
    if (m_abortBtn) m_abortBtn->Show();
    Layout();
}

// =============================================================================
//  LoadChecklist — §6.2 complete implementation
// =============================================================================

void ChecklistPanel::LoadChecklist(const ChecklistUIState& state) {
    // managerState 0 = Idle / 3 = Aborted → show idle view
    if (state.items.empty() || state.managerState == 0 || state.managerState == 3) {
        ShowIdleState();
        return;
    }

    ShowActiveState();

    // Update checklist name
    m_checklistName->SetLabel(wxString::FromUTF8(state.name));

    // Rebuild item rows
    m_itemSizer->Clear(true);

    for (int i = 0; i < static_cast<int>(state.items.size()); ++i) {
        wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);

        // Read-only checkbox: completed indicator
        wxCheckBox* cb = new wxCheckBox(m_scrollPanel, wxID_ANY, "");
        cb->SetValue(state.items[i].completed);
        cb->Enable(false);

        // Challenge label
        wxStaticText* lbl = new wxStaticText(m_scrollPanel, wxID_ANY,
            wxString::FromUTF8(state.items[i].challenge));

        // Response label (shown dimly; pilot reads it as the expected answer)
        wxStaticText* rsp = new wxStaticText(m_scrollPanel, wxID_ANY,
            wxString::FromUTF8("  → " + state.items[i].response));
        wxFont rspFont = rsp->GetFont();
        rspFont.SetPointSize(rspFont.GetPointSize() - 1);
        rsp->SetFont(rspFont);

        if (i == state.currentIndex) {
            lbl->SetForegroundColour(wxColour(255, 220, 50));
            wxFont f = lbl->GetFont();
            f.SetWeight(wxFONTWEIGHT_BOLD);
            lbl->SetFont(f);
            rsp->SetForegroundColour(wxColour(220, 180, 30));
        } else if (state.items[i].completed) {
            lbl->SetForegroundColour(wxColour(100, 200, 100));
            rsp->SetForegroundColour(wxColour(80, 160, 80));
        } else {
            lbl->SetForegroundColour(wxColour(180, 180, 180));
            rsp->SetForegroundColour(wxColour(120, 120, 120));
        }

        row->Add(cb,  0, wxALIGN_CENTRE_VERTICAL | wxRIGHT, 6);
        row->Add(lbl, 0, wxALIGN_CENTRE_VERTICAL);
        row->Add(rsp, 1, wxALIGN_CENTRE_VERTICAL | wxLEFT, 4);
        m_itemSizer->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 4);
    }

    m_scrollPanel->FitInside();
    m_scrollPanel->Layout();

    if (state.currentIndex >= 0 &&
        state.currentIndex < static_cast<int>(state.items.size())) {
        m_scrollPanel->Scroll(0, state.currentIndex * 30);
    }
}

// =============================================================================
//  Event callbacks from MainFrame
// =============================================================================

void ChecklistPanel::OnChecklistUpdate(int currentIndex, int totalItems, 
                                       const wxString& challenge) {
    // Simple update path — just highlight the current item
    // Full state updates come through LoadChecklist()
    
    if (totalItems == 0) {
        OnChecklistClear();
        return;
    }

    // For now, just update the active item highlight
    // Full implementation will rebuild the list via LoadChecklist()
    // when MainFrame has full checklist state
}

void ChecklistPanel::OnChecklistClear() {
    ShowIdleState();
}

// =============================================================================
//  Abort button handler
// =============================================================================

void ChecklistPanel::OnAbortChecklist(wxCommandEvent& /*evt*/) {
    auto* mgr = wxGetApp().GetCoreApp().GetChecklistManager();
    if (mgr) {
        mgr->Abort();
    }
    OnChecklistClear();
}

} // namespace disco
