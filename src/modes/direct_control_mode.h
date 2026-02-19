#pragma once

#include "modes/mode_handler.h"
#include "dcs/dcs_manager.h"
#include <map>
#include <string>

namespace jester {

/**
 * @brief Mode 1: Direct Pilot Control
 * 
 * Handles direct voice commands for aircraft controls:
 * - Gear up/down
 * - Flaps positions
 * - Master arm on/off
 * - Hook up/down
 * - Speed brake
 * - Canopy
 * - Lights
 */
class DirectControlMode : public ModeHandler {
public:
    explicit DirectControlMode(DCSManager& dcsManager);
    ~DirectControlMode() override = default;
    
    std::string GetModeName() const override { return "direct_control"; }
    
    bool HandleIntent(const Intent& intent) override;
    std::string GenerateResponse(const Intent& intent) override;
    bool CanHandle(const Intent& intent) const override;
    
    void OnEnter() override;
    void OnExit() override;
    
private:
    DCSManager& dcs_;
    
    // Execute a direct control command
    bool ExecuteControl(const std::string& control, 
                       const std::string& position);
    
    // Generate confirmation responses
    std::string GenerateConfirmation(const std::string& control,
                                    const std::string& position) const;
    
    // Map command names to DCS-BIOS control names
    std::map<std::string, std::string> controlMappings_;
    
    // Response variations for natural dialogue
    std::vector<std::string> confirmationPrefixes_;
    
    void InitializeControlMappings();
    void InitializeResponses();
};

} // namespace jester
