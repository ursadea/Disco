#pragma once

#include "modes/mode_handler.h"
#include "aircraft/aircraft_module.h"
#include "core/log_manager.h"
#include "conversation/safety_gate.h"
#include <map>
#include <string>
#include <functional>

namespace disco_io { class DiscoIO; }

namespace disco {

class VoiceManager;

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

    // Set voice manager for TTS (for confirmation prompts)
    void SetVoiceManager(VoiceManager* vm) { voice_manager_ = vm; }

    // Check if a safety confirmation is pending
    bool IsAwaitingConfirmation() const { return safety_gate_.IsActive(); }

    // Handle confirmation response from user
    void HandleConfirmationResponse(bool confirmed);

private:
    disco_io::DiscoIO* discoIO_;
    AircraftModule*    aircraft_;
    LogManager*        logger_;  // optional; null if not provided
    VoiceManager*      voice_manager_ = nullptr;

    // C-1/C-2: Safety confirmation gate
    ConfirmationGate safety_gate_;
    std::string pending_command_;
    std::string pending_action_;

    // Check safety level and request confirmation if needed
    bool CheckSafetyAndConfirm(const CommandIntent& cmd, std::string& confirmation_prompt);

    // Execute the pending command after confirmation
    bool ExecutePendingCommand();

    // Generate confirmation responses
    std::string GenerateConfirmation(const std::string& control,
                                    const std::string& position) const;

    // Response variations for natural dialogue
    std::vector<std::string> confirmationPrefixes_;

    void InitializeResponses();
};

} // namespace disco
