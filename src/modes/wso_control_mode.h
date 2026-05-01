#pragma once

#include "modes/mode_handler.h"
#include <map>
#include <string>
#include <vector>

namespace disco_io { class DiscoIO; }

namespace disco {

/**
 * @brief A single WSO/RIO back-seat control entry.
 *
 * name        — voice-side identifier used in intents (e.g. "wso_radar_power")
 * actionPrefix — disco-io action prefix (e.g. "WSO_RADAR_POWER")
 *               The full action sent to disco-io is: actionPrefix + "_" + value
 *               (e.g. "WSO_RADAR_POWER_OPR")
 * validValues  — set of accepted value strings (upper-case)
 * description  — human-readable description for logging
 */
struct WSOControlDef {
    std::string              name;
    std::string              actionPrefix;
    std::vector<std::string> validValues;
    std::string              description;
};

// =============================================================================
/**
 * @brief Mode 5: Direct WSO/RIO Control
 *
 * Handles voice commands addressed to the back-seat Weapon Systems Officer /
 * Radar Intercept Officer.  Commands map 1-to-1 onto disco-io named actions
 * for WSO radar, TACAN, ECM, and countermeasures panels.
 *
 * Design notes
 * ────────────
 * • Mirrors DirectControlMode (Mode 1) structurally; the AircraftModule is NOT
 *   involved here because back-seat controls are not tracked in the pilot-side
 *   AircraftModule catalog.  Instead, WSOControlMode owns its own compact
 *   control table (wsoControls_).
 * • DiscoIO may be nullptr (e.g. unit tests without a DCS connection); commands
 *   are validated and logged but not dispatched in that case.
 * • All response strings use concise WSO-style military phrasing.
 */
class WSOControlMode : public ModeHandler {
public:
    explicit WSOControlMode(disco_io::DiscoIO* discoIO);
    ~WSOControlMode() override = default;

    std::string GetModeName() const override { return "wso_control"; }

    bool HandleIntent(const Intent& intent) override;
    std::string GenerateResponse(const Intent& intent) override;
    bool CanHandle(const Intent& intent) const override;

    void OnEnter() override;
    void OnExit() override;

    // Expose the control table for tests and diagnostics.
    const std::map<std::string, WSOControlDef>& GetControls() const { return wsoControls_; }

private:
    disco_io::DiscoIO* discoIO_;

    // control name (lower-case) → definition
    std::map<std::string, WSOControlDef> wsoControls_;

    // Last accepted command/value for GenerateResponse
    mutable std::string lastControl_;
    mutable std::string lastValue_;

    void InitializeControls();

    // Build a concise WSO-style spoken confirmation.
    std::string BuildResponse(const std::string& control,
                              const std::string& value) const;
};

} // namespace disco
