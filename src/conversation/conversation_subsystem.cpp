#include "conversation/conversation_subsystem.h"
#include <iostream>

namespace jester {

ConversationSubsystem::ConversationSubsystem()
    : pattern_matcher_(std::make_unique<PatternMatcher>())
    , context_(std::make_unique<ConversationContext>())
    , pattern_loader_(std::make_unique<PatternLoader>()) {
    
    // Create resolver and manager (they need references to matcher and context)
    resolver_ = std::make_unique<IntentResolver>(*pattern_matcher_, *context_);
    manager_ = std::make_unique<ConversationManager>(*resolver_, *context_);
}

bool ConversationSubsystem::Initialize() {
    std::cout << "[ConversationSubsystem] Initializing...\n";
    
    // Set default mode
    context_->SetActiveMode("direct_control");
    
    std::cout << "[ConversationSubsystem] Initialized successfully\n";
    return true;
}

bool ConversationSubsystem::LoadPatterns(const std::string& common_patterns_file,
                                         const std::string& aircraft_patterns_file) {
    std::cout << "[ConversationSubsystem] Loading patterns...\n";
    
    // Load common patterns
    if (!pattern_loader_->LoadFromFile(*pattern_matcher_, common_patterns_file)) {
        std::cerr << "[ConversationSubsystem] Failed to load common patterns: " 
                  << pattern_loader_->GetLastError() << "\n";
        return false;
    }
    
    std::cout << "[ConversationSubsystem] Loaded common patterns from " 
              << common_patterns_file << "\n";
    
    // Load aircraft-specific patterns
    if (!pattern_loader_->LoadFromFile(*pattern_matcher_, aircraft_patterns_file)) {
        std::cerr << "[ConversationSubsystem] Failed to load aircraft patterns: " 
                  << pattern_loader_->GetLastError() << "\n";
        return false;
    }
    
    std::cout << "[ConversationSubsystem] Loaded aircraft patterns from " 
              << aircraft_patterns_file << "\n";
    
    std::cout << "[ConversationSubsystem] Total patterns loaded: " 
              << pattern_matcher_->GetPatternCount() << "\n";
    
    return true;
}

void ConversationSubsystem::ProcessSpeech(const std::string& text, float asr_confidence) {
    manager_->ProcessSpeech(text, asr_confidence);
}

void ConversationSubsystem::RegisterIntentHandler(Intent::Type type, 
                                                  ConversationManager::IntentHandler handler) {
    manager_->RegisterIntentHandler(type, handler);
}

void ConversationSubsystem::RegisterResponseCallback(ConversationManager::ResponseCallback callback) {
    manager_->RegisterResponseCallback(callback);
}

void ConversationSubsystem::PrintHistory(int count) const {
    auto history = context_->GetRecentHistory(count);
    
    std::cout << "\n=== Recent Conversation History ===\n";
    for (const auto& [speaker, text] : history) {
        std::cout << SpeakerToString(speaker) << ": " << text << "\n";
    }
    std::cout << "===================================\n\n";
}

} // namespace jester
