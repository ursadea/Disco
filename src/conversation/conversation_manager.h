#pragma once

#include "conversation/intent.h"
#include "conversation/intent_resolver.h"
#include "conversation/conversation_context.h"
#include <string>
#include <functional>
#include <atomic>
#include <memory>

namespace jester {

// Forward declarations for future subsystems
class ModeController;
class TTSEngine;

class ConversationManager {
public:
    using IntentHandler = std::function<void(const Intent&)>;
    using ResponseCallback = std::function<void(const std::string&)>;
    
    ConversationManager(IntentResolver& resolver, ConversationContext& context);
    ~ConversationManager() = default;
    
    // Process incoming ASR result
    void ProcessSpeech(const std::string& text, float asr_confidence = 1.0f);
    
    // Register intent handlers
    void RegisterIntentHandler(Intent::Type type, IntentHandler handler);
    
    // Register response callback (for TTS)
    void RegisterResponseCallback(ResponseCallback callback);
    
    // Crew speaks to pilot (queues TTS)
    void CrewSays(const std::string& text, bool wait_for_response = false);
    
    // Check if crew is currently speaking
    bool IsCrewSpeaking() const { return crew_speaking_; }
    
    // Allow interruptions
    void InterruptCrew();
    
    // Configuration
    void SetMinimumASRConfidence(float confidence) { min_asr_confidence_ = confidence; }
    float GetMinimumASRConfidence() const { return min_asr_confidence_; }
    
private:
    IntentResolver& resolver_;
    ConversationContext& context_;
    
    std::map<Intent::Type, IntentHandler> intent_handlers_;
    ResponseCallback response_callback_;
    
    std::atomic<bool> crew_speaking_;
    float min_asr_confidence_;
    
    // Handle resolved intent
    void HandleIntent(std::unique_ptr<Intent> intent);
    
    // Synthesize response
    void SynthesizeResponse(const std::string& text);
    
    // Default handlers for common intents
    void HandleUnknownIntent(const Intent& intent);
    void HandleConfirmation(const Intent& intent);
    void HandleNegation(const Intent& intent);
    void HandleCorrection(const Intent& intent);
};

} // namespace jester
