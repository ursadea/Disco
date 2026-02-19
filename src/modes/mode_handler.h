#pragma once

#include "conversation/intent.h"
#include "dcs/dcs_state.h"
#include <string>
#include <memory>

namespace jester {

// Forward declarations
class DCSManager;

/**
 * @brief Base class for operational mode handlers
 * 
 * Each mode implements specific behavior for handling intents
 * and generating appropriate responses based on the current mode.
 */
class ModeHandler {
public:
    virtual ~ModeHandler() = default;
    
    /**
     * @brief Get the name of this mode
     */
    virtual std::string GetModeName() const = 0;
    
    /**
     * @brief Handle an intent in this mode
     * @param intent The intent to handle
     * @return true if the intent was handled, false otherwise
     */
    virtual bool HandleIntent(const Intent& intent) = 0;
    
    /**
     * @brief Generate a response for an intent
     * @param intent The intent to respond to
     * @return Response text for TTS
     */
    virtual std::string GenerateResponse(const Intent& intent) = 0;
    
    /**
     * @brief Called when entering this mode
     */
    virtual void OnEnter() {}
    
    /**
     * @brief Called when exiting this mode
     */
    virtual void OnExit() {}
    
    /**
     * @brief Update mode state (called periodically)
     * @param deltaTime Time since last update in seconds
     */
    virtual void Update(float deltaTime) {}
    
    /**
     * @brief Check if this mode can handle the given intent
     * @param intent The intent to check
     * @return true if this mode can handle the intent
     */
    virtual bool CanHandle(const Intent& intent) const {
        return false;
    }
    
protected:
    ModeHandler() = default;
};

/**
 * @brief Mode controller manages switching between operational modes
 */
class ModeController {
public:
    ModeController();
    ~ModeController();
    
    /**
     * @brief Register a mode handler
     * @param modeName Name of the mode
     * @param handler Handler instance
     */
    void RegisterMode(const std::string& modeName, 
                     std::unique_ptr<ModeHandler> handler);
    
    /**
     * @brief Switch to a different mode
     * @param modeName Name of the mode to switch to
     * @return true if switch was successful
     */
    bool SwitchMode(const std::string& modeName);
    
    /**
     * @brief Get the current active mode name
     */
    std::string GetCurrentMode() const;
    
    /**
     * @brief Get the current mode handler
     */
    ModeHandler* GetCurrentHandler() const;
    
    /**
     * @brief Handle an intent using the current mode
     * @param intent The intent to handle
     * @return true if handled successfully
     */
    bool HandleIntent(const Intent& intent);
    
    /**
     * @brief Generate response using the current mode
     * @param intent The intent to respond to
     * @return Response text
     */
    std::string GenerateResponse(const Intent& intent);
    
    /**
     * @brief Update current mode
     * @param deltaTime Time since last update in seconds
     */
    void Update(float deltaTime);
    
    /**
     * @brief Get list of available modes
     */
    std::vector<std::string> GetAvailableModes() const;
    
private:
    std::map<std::string, std::unique_ptr<ModeHandler>> modes_;
    std::string currentMode_;
    ModeHandler* currentHandler_;
};

} // namespace jester
