#pragma once

#include "modes/mode_handler.h"
#include "aircraft/aircraft_module.h"
#include "core/log_manager.h"
#include <map>
#include <string>

namespace disco_io { class DiscoIO; }

namespace disco {

/**
 * @brief Mode 1: Direct Pilot Control
 * 
 * Handles direct voice commands for aircraft controls using the active aircraft module.
 * This mode provides immediate, direct control execution with natural language responses.
 */
class DirectControlMode : public ModeHandler {
public:
    DirectControlMode(disco_io::DiscoIO* discoIO,
                      AircraftModule*    aircraftModule,
                      LogManager*        logger = nullptr);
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
    disco_io::DiscoIO* discoIO_;
    AircraftModule*    aircraft_;
    LogManager*        logger_;  // optional; null if not provided

    // Generate confirmation responses
    std::string GenerateConfirmation(const std::string& control,
                                    const std::string& position) const;

    // Response variations for natural dialogue
    std::vector<std::string> confirmationPrefixes_;

    void InitializeResponses();
};

} // namespace disco
