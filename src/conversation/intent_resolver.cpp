#include "conversation/intent_resolver.h"

namespace jester {

IntentResolver::IntentResolver(PatternMatcher& matcher, ConversationContext& context)
    : pattern_matcher_(matcher)
    , context_(context)
    , min_confidence_(0.6f) {
}

std::unique_ptr<Intent> IntentResolver::Resolve(const std::string& text) {
    return Resolve(text, 1.0f);
}

std::unique_ptr<Intent> IntentResolver::Resolve(const std::string& text, float asr_confidence) {
    // First pass: pattern matching
    auto intent = pattern_matcher_.Match(text);
    
    if (!intent) {
        auto unknown = std::make_unique<Intent>();
        unknown->type = Intent::Type::UNKNOWN;
        unknown->raw_text = text;
        unknown->confidence = 0.0f;
        return unknown;
    }
    
    // Adjust confidence based on ASR quality
    intent->confidence *= asr_confidence;
    
    // Second pass: apply conversational context
    intent = ApplyContext(std::move(intent));
    
    // Third pass: disambiguation if needed
    if (intent->confidence < min_confidence_) {
        intent = DisambiguateIfNeeded(std::move(intent));
    }
    
    return intent;
}

void IntentResolver::LoadPatterns(const std::string& aircraft_module) {
    // TODO: Load patterns from file
    // For now, this is a placeholder
    (void)aircraft_module;
}

void IntentResolver::SetActiveMode(const std::string& mode_name) {
    context_.SetActiveMode(mode_name);
}

std::unique_ptr<Intent> IntentResolver::ApplyContext(std::unique_ptr<Intent> intent) {
    // If in checklist mode and user says "check", it's a checklist response
    if (context_.GetActiveMode() == "checklist" && 
        intent->type == Intent::Type::CONFIRMATION) {
        
        auto checklist_intent = std::make_unique<ChecklistResponseIntent>();
        checklist_intent->item_id = context_.GetCurrentChecklistItem();
        checklist_intent->confirmed = true;
        checklist_intent->confidence = 1.0f;
        checklist_intent->raw_text = intent->raw_text;
        return checklist_intent;
    }
    
    // If in checklist mode and user says "no", it's a checklist failure
    if (context_.GetActiveMode() == "checklist" && 
        intent->type == Intent::Type::NEGATION) {
        
        auto checklist_intent = std::make_unique<ChecklistResponseIntent>();
        checklist_intent->item_id = context_.GetCurrentChecklistItem();
        checklist_intent->confirmed = false;
        checklist_intent->confidence = 1.0f;
        checklist_intent->raw_text = intent->raw_text;
        return checklist_intent;
    }
    
    // If expecting confirmation and user says "yes"
    if (context_.IsAwaitingConfirmation() && 
        intent->type == Intent::Type::CONFIRMATION) {
        
        intent->confidence = 1.0f;  // Boost confidence
    }
    
    // If expecting confirmation and user says "no"
    if (context_.IsAwaitingConfirmation() && 
        intent->type == Intent::Type::NEGATION) {
        
        intent->confidence = 1.0f;  // Boost confidence
    }
    
    // Adjust confidence based on context
    float adjusted = AdjustConfidence(intent.get(), intent->confidence);
    intent->confidence = adjusted;
    
    return intent;
}

std::unique_ptr<Intent> IntentResolver::DisambiguateIfNeeded(std::unique_ptr<Intent> intent) {
    // For now, just mark as low confidence
    // Future: Could trigger clarification questions
    
    if (intent->confidence < min_confidence_) {
        // Mark as unknown if too low confidence
        auto unknown = std::make_unique<Intent>();
        unknown->type = Intent::Type::UNKNOWN;
        unknown->raw_text = intent->raw_text;
        unknown->confidence = intent->confidence;
        return unknown;
    }
    
    return intent;
}

float IntentResolver::AdjustConfidence(const Intent* intent, float base_confidence) const {
    float adjusted = base_confidence;
    
    // Boost confidence if in relevant mode
    if (intent->type == Intent::Type::CONFIRMATION || 
        intent->type == Intent::Type::NEGATION) {
        
        if (context_.IsAwaitingConfirmation()) {
            adjusted = std::min(1.0f, adjusted + 0.2f);
        }
    }
    
    // Boost confidence for checklist responses in checklist mode
    if (intent->type == Intent::Type::CHECKLIST_RESPONSE) {
        if (context_.GetActiveMode() == "checklist") {
            adjusted = std::min(1.0f, adjusted + 0.1f);
        }
    }
    
    return adjusted;
}

} // namespace jester
