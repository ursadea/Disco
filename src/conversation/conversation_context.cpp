#include "conversation/conversation_context.h"
#include <algorithm>

namespace jester {

void ConversationContext::SetActiveMode(const std::string& mode) {
    std::lock_guard<std::mutex> lock(mutex_);
    active_mode_ = mode;
}

std::string ConversationContext::GetActiveMode() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_mode_;
}

void ConversationContext::SetCurrentSpeaker(Speaker speaker) {
    std::lock_guard<std::mutex> lock(mutex_);
    current_speaker_ = speaker;
}

ConversationContext::Speaker ConversationContext::GetCurrentSpeaker() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_speaker_;
}

void ConversationContext::SetAwaitingConfirmation(bool waiting, const std::string& for_what) {
    std::lock_guard<std::mutex> lock(mutex_);
    awaiting_confirmation_ = waiting;
    confirmation_subject_ = for_what;
}

bool ConversationContext::IsAwaitingConfirmation() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return awaiting_confirmation_;
}

std::string ConversationContext::GetConfirmationSubject() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return confirmation_subject_;
}

void ConversationContext::SetCurrentChecklistItem(const std::string& item_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    current_checklist_item_ = item_id;
}

std::string ConversationContext::GetCurrentChecklistItem() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_checklist_item_;
}

void ConversationContext::SetPendingQuestion(const std::string& question) {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_question_ = question;
}

std::string ConversationContext::GetPendingQuestion() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pending_question_;
}

void ConversationContext::ClearPendingQuestion() {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_question_.clear();
}

void ConversationContext::RecordUtterance(Speaker speaker, const std::string& text) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    history_.push_back({speaker, text});
    
    // Keep only last 20 utterances
    if (history_.size() > 20) {
        history_.pop_front();
    }
}

std::vector<std::pair<ConversationContext::Speaker, std::string>> 
ConversationContext::GetRecentHistory(int count) const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    std::vector<std::pair<Speaker, std::string>> result;
    
    int start = std::max(0, static_cast<int>(history_.size()) - count);
    for (int i = start; i < static_cast<int>(history_.size()); ++i) {
        result.push_back(history_[i]);
    }
    
    return result;
}

void ConversationContext::SetLastCommand(const std::string& command) {
    std::lock_guard<std::mutex> lock(mutex_);
    last_command_ = command;
}

std::string ConversationContext::GetLastCommand() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_command_;
}

void ConversationContext::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    active_mode_.clear();
    current_speaker_ = Speaker::NONE;
    awaiting_confirmation_ = false;
    confirmation_subject_.clear();
    current_checklist_item_.clear();
    pending_question_.clear();
    last_command_.clear();
    history_.clear();
}

const char* SpeakerToString(ConversationContext::Speaker speaker) {
    switch (speaker) {
        case ConversationContext::Speaker::PILOT: return "PILOT";
        case ConversationContext::Speaker::CREW: return "CREW";
        case ConversationContext::Speaker::NONE: return "NONE";
        default: return "INVALID";
    }
}

} // namespace jester
