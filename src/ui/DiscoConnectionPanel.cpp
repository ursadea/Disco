#include "ui/DiscoConnectionPanel.h"

#include <algorithm>  // std::min

// =============================================================================
//  DiscoConnectionPanel.cpp — UI Spec §5 (Connection tab)
//
//  Vertical sizer proportions map the spec's bottom-up Y% positions to a
//  top-down wxBoxSizer.  Total of all proportions = 100 so each unit ≡ 1%.
//
//  Top-down layout (proportions):
//    22  — top space       (spec bottom 0 → 78 top edge of A)
//     6  — A header
//     4  — gap
//    10  — B status row
//     5  — gap
//     1  — E separator
//     5  — gap
//     5  — F module header
//     3  — gap
//     6  — G module value
//     6  — gap
//     5  — H UDP port
//    22  — bottom space
//  ——————
//   100
// =============================================================================

namespace disco {

// =============================================================================
//  DiscoStatusLight — event table
// =============================================================================
wxBEGIN_EVENT_TABLE(DiscoStatusLight, wxPanel)
    EVT_PAINT(DiscoStatusLight::OnPaint)
    EVT_ERASE_BACKGROUND(DiscoStatusLight::OnEraseBackground)
wxEND_EVENT_TABLE()

DiscoStatusLight::DiscoStatusLight(wxWindow* parent, wxWindowID id)
    : wxPanel(parent, id)
{
    // Enforce minimum size so the sizer never collapses the circle (§10)
    SetMinSize(wxSize(16, 16));
}

void DiscoStatusLight::SetConnected(bool connected) {
    m_connected = connected;
    Refresh();
}

void DiscoStatusLight::OnPaint(wxPaintEvent& /*evt*/) {
    wxPaintDC dc(this);
    wxSize sz = GetClientSize();
    int diameter = std::min(sz.x, sz.y) - 4;
    if (diameter < 4) diameter = 4;
    const int x = (sz.x - diameter) / 2;
    const int y = (sz.y - diameter) / 2;
    // Fill colour: green when connected, red when disconnected (§5.3 Element C)
    dc.SetBrush(wxBrush(m_connected ? wxColour(0, 204, 68)
                                    : wxColour(204, 34, 0)));
    // Border colour comes from SetForegroundColour, updated by ApplyTheme (§8)
    dc.SetPen(wxPen(GetForegroundColour(), 1));
    dc.DrawEllipse(x, y, diameter, diameter);
}

void DiscoStatusLight::OnEraseBackground(wxEraseEvent& /*evt*/) {
    // Suppress default erase to eliminate flicker on repaint
}

// =============================================================================
//  DiscoConnectionPanel — constructor
// =============================================================================
DiscoConnectionPanel::DiscoConnectionPanel(wxWindow* parent, wxWindowID id)
    : wxPanel(parent, id)
{
    // ── Element A — Section header "DCS-BIOS Connection" ─────────────────────
    auto* headerLabel = new wxStaticText(this, wxID_ANY,
                                         "DCS-BIOS Connection",
                                         wxDefaultPosition, wxDefaultSize,
                                         wxALIGN_CENTER | wxST_NO_AUTORESIZE);
    headerLabel->SetFont(MakeSectionHeaderFont());

    // ── Elements C + D — Status light + text label ───────────────────────────
    m_statusLight = new DiscoStatusLight(this);

    m_statusLabel = new wxStaticText(this, wxID_ANY, "Not Connected",
                                     wxDefaultPosition, wxDefaultSize,
                                     wxALIGN_LEFT);

    // ── Element E — Horizontal separator line ─────────────────────────────────
    auto* separator = new wxStaticLine(this, wxID_ANY,
                                       wxDefaultPosition, wxDefaultSize,
                                       wxLI_HORIZONTAL);

    // ── Element F — "Active Aircraft Module" sub-header ──────────────────────
    auto* moduleHeader = new wxStaticText(this, wxID_ANY,
                                          "Active Aircraft Module",
                                          wxDefaultPosition, wxDefaultSize,
                                          wxALIGN_CENTER | wxST_NO_AUTORESIZE);
    moduleHeader->SetFont(MakeSubHeaderFont());

    // ── Element G — Aircraft module value ────────────────────────────────────
    m_aircraftLabel = new wxStaticText(this, wxID_ANY,
                                       "None Detected",
                                       wxDefaultPosition, wxDefaultSize,
                                       wxALIGN_CENTER | wxST_NO_AUTORESIZE);
    m_aircraftLabel->SetFont(MakeBodyBoldFont());

    // ── Element H — UDP port caption ─────────────────────────────────────────
    m_portLabel = new wxStaticText(this, wxID_ANY,
                                   "UDP Port: 7778",
                                   wxDefaultPosition, wxDefaultSize,
                                   wxALIGN_CENTER | wxST_NO_AUTORESIZE);
    m_portLabel->SetFont(MakeCaptionFont());

    // =========================================================================
    //  Sizer layout  (top-down proportional, see file header for percentages)
    // =========================================================================
    auto* vSizer = new wxBoxSizer(wxVERTICAL);

    // — Top space (22%) ————————————————————————————————————————————————————————
    vSizer->AddStretchSpacer(22);

    // — A: header, centred at 50% width (25% margins each side) ——————————————
    {
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->AddStretchSpacer(25);
        row->Add(headerLabel, 50, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        row->AddStretchSpacer(25);
        vSizer->Add(row, 6, wxEXPAND);
    }

    vSizer->AddStretchSpacer(4);

    // — B: status row — light (5%) | gap (6% of inner) | label (89% of inner)
    //   Inner = 50% panel; so light = 5% panel, gap = 3% panel, label = 42% panel
    {
        auto* bOuter = new wxBoxSizer(wxHORIZONTAL);
        bOuter->AddStretchSpacer(25);
        auto* bInner = new wxBoxSizer(wxHORIZONTAL);
        bInner->Add(m_statusLight, 5,  wxEXPAND | wxALIGN_CENTER_VERTICAL);
        bInner->AddStretchSpacer(6);
        bInner->Add(m_statusLabel, 89, wxALIGN_CENTER_VERTICAL);
        bOuter->Add(bInner, 50, wxEXPAND);
        bOuter->AddStretchSpacer(25);
        vSizer->Add(bOuter, 10, wxEXPAND);
    }

    vSizer->AddStretchSpacer(5);

    // — E: separator, 15% margins each side → 70% width ——————————————————————
    {
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->AddStretchSpacer(15);
        row->Add(separator, 70, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        row->AddStretchSpacer(15);
        vSizer->Add(row, 1, wxEXPAND);
    }

    vSizer->AddStretchSpacer(5);

    // — F: module header, centred at 50% ————————————————————————————————————
    {
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->AddStretchSpacer(25);
        row->Add(moduleHeader, 50, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        row->AddStretchSpacer(25);
        vSizer->Add(row, 5, wxEXPAND);
    }

    vSizer->AddStretchSpacer(3);

    // — G: module value, centred at 50% ————————————————————————————————————
    {
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->AddStretchSpacer(25);
        row->Add(m_aircraftLabel, 50, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        row->AddStretchSpacer(25);
        vSizer->Add(row, 6, wxEXPAND);
    }

    vSizer->AddStretchSpacer(6);

    // — H: UDP port caption, centred at 40% (30% margins each side) ——————————
    {
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->AddStretchSpacer(30);
        row->Add(m_portLabel, 40, wxEXPAND | wxALIGN_CENTER_VERTICAL);
        row->AddStretchSpacer(30);
        vSizer->Add(row, 5, wxEXPAND);
    }

    // — Bottom space (22%) ——————————————————————————————————————————————————————
    vSizer->AddStretchSpacer(22);

    SetSizer(vSizer);
}

// =============================================================================
//  Public interface
// =============================================================================

void DiscoConnectionPanel::SetConnected(bool connected,
                                        const wxString& aircraft) {
    m_statusLight->SetConnected(connected);
    m_statusLabel->SetLabel(connected ? "Connected" : "Not Connected");
    if (connected && !aircraft.IsEmpty()) {
        m_aircraftLabel->SetLabel(aircraft);
    } else if (!connected) {
        m_aircraftLabel->SetLabel("None Detected");
    }
    Layout();
}

void DiscoConnectionPanel::SetUdpPort(int port) {
    m_portLabel->SetLabel(wxString::Format("UDP Port: %d", port));
    Layout();
}

void DiscoConnectionPanel::UpdateTheme(const DiscoTheme& theme) {
    // Element H uses secondary/muted text colour (§5.3, §8)
    m_portLabel->SetForegroundColour(theme.textSecondary);
    m_portLabel->Refresh();
}

} // namespace disco

