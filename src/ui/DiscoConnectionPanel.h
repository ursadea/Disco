#pragma once

#include <wx/wx.h>
#include <wx/statline.h>
#include "ui/disco_theme.h"

// =============================================================================
//  DiscoConnectionPanel — Tab 0: DCS-BIOS connection status (UI Spec §5)
// =============================================================================

namespace disco {

// -----------------------------------------------------------------------------
//  DiscoStatusLight — custom-painted connection indicator (UI Spec §5, §11.3)
//
//  Draws a filled circle whose colour indicates connected/disconnected state.
//  The border pen colour tracks the panel foreground so it updates with the
//  active theme automatically (ApplyTheme sets SetForegroundColour on this
//  panel, which OnPaint reads via GetForegroundColour()).
// -----------------------------------------------------------------------------
class DiscoStatusLight : public wxPanel {
public:
    explicit DiscoStatusLight(wxWindow* parent, wxWindowID id = wxID_ANY);

    /// Update connection state and repaint.
    void SetConnected(bool connected);

    bool IsConnected() const { return m_connected; }

private:
    bool m_connected = false;

    void OnPaint(wxPaintEvent& evt);
    void OnEraseBackground(wxEraseEvent& evt);

    wxDECLARE_EVENT_TABLE();
};

// -----------------------------------------------------------------------------
//  DiscoConnectionPanel
// -----------------------------------------------------------------------------
class DiscoConnectionPanel : public wxPanel {
public:
    explicit DiscoConnectionPanel(wxWindow* parent, wxWindowID id = wxID_ANY);

    /// Update DCS-BIOS connection state.
    /// When connected==false, aircraft is ignored and shows "None Detected".
    void SetConnected(bool connected,
                      const wxString& aircraft = wxEmptyString);

    /// Update the displayed UDP port number.
    void SetUdpPort(int port);

    /// Apply per-element theme overrides (secondary text colour for Element H).
    /// Called by MainFrame::ApplyThemeToAll() after the recursive ApplyTheme pass.
    void UpdateTheme(const DiscoTheme& theme);

private:
    DiscoStatusLight* m_statusLight   = nullptr;  // Element C
    wxStaticText*     m_statusLabel   = nullptr;  // Element D
    wxStaticText*     m_aircraftLabel = nullptr;  // Element G
    wxStaticText*     m_portLabel     = nullptr;  // Element H
};

} // namespace disco
