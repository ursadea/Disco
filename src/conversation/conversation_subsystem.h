#pragma once

#include "conversation/intent.h"
#include "conversation/pattern_matcher.h"
#include "conversation/conversation_context.h"
#include "conversation/intent_resolver.h"
#include "conversation/conversation_manager.h"
#include "conversation/pattern_loader.h"
#include <memory>

namespace jester {

// Conversation subsystem facade for easy initialization
class ConversationSubsystem {
public:
    ConversationSubsystem();
    ~ConversationSubsystem() = default;
    
    // Initialize the conversation system
    bool Initialize();
    
    // Load patterns from files
    bool LoadPatterns(const std::string& common_patterns_file,
                     const std::string& aircraft_patterns_file);
    
    // Process incoming speech
    void ProcessSpeech(const std::string& text, float asr_confidence = 1.0f);
    
    // Register intent handler
    void RegisterIntentHandler(Intent::Type type, 
                              ConversationManager::IntentHandler handler);
    
    // Register response callback (for TTS)
    void RegisterResponseCallback(ConversationManager::ResponseCallback callback);
    
    // Access to components
    PatternMatcher& GetPatternMatcher() { return *pattern_matcher_; }
    ConversationContext& GetContext() { return *context_; }
    IntentResolver& GetResolver() { return *resolver_; }
    ConversationManager& GetManager() { return *manager_; }
    
    // Utility: Print recent conversation history
    void PrintHistory(int count = 5) const;
    
private:
    std::unique_ptr<PatternMatcher> pattern_matcher_;
    std::unique_ptr<ConversationContext> context_;
    std::unique_ptr<IntentResolver> resolver_;
    std::unique_ptr<ConversationManager> manager_;
    std::unique_ptr<PatternLoader> pattern_loader_;
};

} // namespace jester
