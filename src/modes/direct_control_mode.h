#pragma once

#include "modes/mode_handler.h"
#include "aircraft/aircraft_module.h"
#include <map>
#include <string>

namespace disco {

// Forward declaration — defined in Phase 3 (src/dcs/DiscoExportInterface.h)
class DiscoExportInterface;
class DiscoCommandTable;

/**
 * @brief Mode 1: Direct Pilot Control
 * 
 * Handles direct voice commands for aircraft controls using the active aircraft module.
 * This mode provides immediate, direct control execution with natural language responses.
 */
class DirectControlMode : public ModeHandler {
public:
    DirectControlMode(DiscoExportInterface* dcsInterface, 
                     AircraftModule* aircraftModule,
                     DiscoCommandTable* commandTable = nullptr);
    ~DirectControlMode() override = default;

    std::string GetModeName() const override { return "direct_control"; }

    bool HandleIntent(const Intent& intent) override;
    std::string GenerateResponse(const Intent& intent) override;
    bool CanHandle(const Intent& intent) const override;

    void OnEnter() override;
    void OnExit() override;

    // Set active aircraft module
    void SetAircraftModule(AircraftModule* module) { aircraft_ = module; }

private:
    DiscoExportInterface* dcs_;
    AircraftModule* aircraft_;
    DiscoCommandTable* commandTable_;

    // Generate confirmation responses
    std::string GenerateConfirmation(const std::string& control,
                                    const std::string& position) const;

    // Response variations for natural dialogue
    std::vector<std::string> confirmationPrefixes_;

    void InitializeResponses();
};

} // namespace disco
