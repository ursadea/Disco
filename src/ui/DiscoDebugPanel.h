#pragma once

#include <wx/wx.h>
#include <wx/choice.h>
#include <wx/textctrl.h>

#include "ui/disco_theme.h"
#include "ui/DiscoConnectionPanel.h"

namespace disco {

enum DiscoDebugIDs {
    ID_DEBUG_MODE_CHOICE        = wxID_HIGHEST + 100,
    ID_DEBUG_CLEAR_RECEIVED     = wxID_HIGHEST + 101,
    ID_DEBUG_CLEAR_DCSBIOS      = wxID_HIGHEST + 102,
    ID_DEBUG_RECEIVED_TEXTCTRL  = wxID_HIGHEST + 103,
    ID_DEBUG_DCS_TEXTCTRL       = wxID_HIGHEST + 104,
};

class DiscoDebugPanel : public wxPanel {
public:
    explicit DiscoDebugPanel(wxWindow* parent, wxWindowID id = wxID_ANY);

    void AppendReceived(const wxString& text);
    void AppendDCSBIOS(const wxString& text);
    void SetTTSActive(bool active);
    void UpdateTheme(const DiscoTheme& theme);

private:
    wxChoice*         m_modeChoice       = nullptr;
    wxTextCtrl*       m_receivedText     = nullptr;
    wxTextCtrl*       m_dcsText          = nullptr;
    wxButton*         m_clearReceivedBtn = nullptr;
    wxButton*         m_clearDcsBtn      = nullptr;
    DiscoStatusLight* m_ttsLight         = nullptr;
    wxStaticText*     m_ttsStatusLabel   = nullptr;
    DiscoTheme        m_currentTheme{};

    bool IsDCSBIOSMode(int modeIndex) const;
    wxString GetTimestamp() const;

    void OnModeSelected(wxCommandEvent& evt);
    void OnClearReceived(wxCommandEvent& evt);
    void OnClearDCS(wxCommandEvent& evt);
};

} // namespace disco
