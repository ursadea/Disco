#include "conversation/conversation_manager.h"
#include <iostream>

namespace jester {

ConversationManager::ConversationManager(IntentResolver& resolver, ConversationContext& context)
    : resolver_(resolver)
    , context_(context)
    , crew_speaking_(false)
    , min_asr_confidence_(0.6f) {
    
    // Register default handlers
    RegisterIntentHandler(Intent::Type::UNKNOWN, 
        [this](const Intent& intent) { HandleUnknownIntent(intent); });
    
    RegisterIntentHandler(Intent::Type::CONFIRMATION,
        [this](const Intent& intent) { HandleConfirmation(intent); });
    
    RegisterIntentHandler(Intent::Type::NEGATION,
        [this](const Intent& intent) { HandleNegation(intent); });
    
    RegisterIntentHandler(Intent::Type::CORRECTION,
        [this](const Intent& intent) { HandleCorrection(intent); });
}

void ConversationManager::ProcessSpeech(const std::string& text, float asr_confidence) {
    // Log the speech
    std::cout << "[ConversationManager] Processing speech: \"" << text 
              << "\" (confidence: " << asr_confidence << ")\n";
    
    // Check ASR confidence
    if (asr_confidence < min_asr_confidence_) {
        std::cout << "[ConversationManager] Low ASR confidence, requesting repeat\n";
        CrewSays("Say again, didn't copy.", true);
        return;
    }
    
    // Record pilot utterance
    context_.RecordUtterance(ConversationContext::Speaker::PILOT, text);
    
    // Resolve intent
    auto intent = resolver_.Resolve(text, asr_confidence);
    
    if (!intent) {
        std::cout << "[ConversationManager] Failed to resolve intent\n";
        CrewSays("I don't understand.", true);
        return;
    }
    
    std::cout << "[ConversationManager] Resolved intent: " 
              << IntentTypeToString(intent->type) 
              << " (confidence: " << intent->confidence << ")\n";
    
    // Handle the intent
    HandleIntent(std::move(intent));
}

void ConversationManager::RegisterIntentHandler(Intent::Type type, IntentHandler handler) {
    intent_handlers_[type] = handler;
}

void ConversationManager::RegisterResponseCallback(ResponseCallback callback) {
    response_callback_ = callback;
}

void ConversationManager::CrewSays(const std::string& text, bool wait_for_response) {
    std::cout << "[ConversationManager] Crew says: \"" << text << "\"\n";
    
    crew_speaking_ = true;
    
    // Record crew utterance
    context_.RecordUtterance(ConversationContext::Speaker::CREW, text);
    
    // Set awaiting response flag
    if (wait_for_response) {
        context_.SetAwaitingConfirmation(true, text);
    }
    
    // Synthesize response
    SynthesizeResponse(text);
    
    crew_speaking_ = false;
}

void ConversationManager::InterruptCrew() {
    std::cout << "[ConversationManager] Crew interrupted\n";
    crew_speaking_ = false;
    context_.SetAwaitingConfirmation(false);
}

void ConversationManager::HandleIntent(std::unique_ptr<Intent> intent) {
    // Find handler for this intent type
    auto it = intent_handlers_.find(intent->type);
    
    if (it != intent_handlers_.end()) {
        // Call registered handler
        it->second(*intent);
    } else {
        // No handler registered, log warning
        std::cout << "[ConversationManager] No handler for intent type: " 
                  << IntentTypeToString(intent->type) << "\n";
    }
}

void ConversationManager::SynthesizeResponse(const std::string& text) {
    if (response_callback_) {
        response_callback_(text);
    }
}

void ConversationManager::HandleUnknownIntent(const Intent& intent) {
    std::cout << "[ConversationManager] Unknown intent: \"" << intent.raw_text << "\"\n";
    
    // Try to be helpful
    CrewSays("I don't understand. Say again or try 'help'.", true);
}

void ConversationManager::HandleConfirmation(const Intent& intent) {
    std::cout << "[ConversationManager] Confirmation received\n";
    
    if (context_.IsAwaitingConfirmation()) {
        std::string subject = context_.GetConfirmationSubject();
        std::cout << "[ConversationManager] Confirmed: " << subject << "\n";
        
        // Clear confirmation flag
        context_.SetAwaitingConfirmation(false);
        
        // Acknowledge
        CrewSays("Roger.");
    }
}

void ConversationManager::HandleNegation(const Intent& intent) {
    std::cout << "[ConversationManager] Negation received\n";
    
    if (context_.IsAwaitingConfirmation()) {
        std::string subject = context_.GetConfirmationSubject();
        std::cout << "[ConversationManager] Negated: " << subject << "\n";
        
        // Clear confirmation flag
        context_.SetAwaitingConfirmation(false);
        
        // Acknowledge
        CrewSays("Understood, standing by.");
    }
}

void ConversationManager::HandleCorrection(const Intent& intent) {
    std::cout << "[ConversationManager] Correction received: \"" << intent.raw_text << "\"\n";
    
    // Cancel last command if any
    std::string last_cmd = context_.GetLastCommand();
    if (!last_cmd.empty()) {
        std::cout << "[ConversationManager] Cancelling: " << last_cmd << "\n";
        CrewSays("Cancelling " + last_cmd + ".");
        context_.SetLastCommand("");
    } else {
        CrewSays("Nothing to cancel.");
    }
}

} // namespace jester
